#include "SyncParked.h"

#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "SyncFiles.h"

namespace SyncParked {
namespace {
constexpr size_t SLOT_SIZE = 384;
constexpr uint8_t SLOT_VERSION = 1;

// Slot layout (little-endian): version, hashCount, flags, reserved, 4 x 16-byte
// hashes, percentage (float), timestamp (int64), pctQ, spine, page, pages,
// paragraph, device[32], xpath length (u16), xpath[252], CRC32 of the rest.
struct Layout {
  static constexpr size_t VERSION = 0;
  static constexpr size_t HASH_COUNT = 1;
  static constexpr size_t FLAGS = 2;
  static constexpr size_t HASHES = 4;
  static constexpr size_t PERCENTAGE = HASHES + MAX_HASHES * 16;  // 68
  static constexpr size_t TIMESTAMP = PERCENTAGE + 4;             // 72
  static constexpr size_t PCTQ = TIMESTAMP + 8;                   // 80
  static constexpr size_t SPINE = PCTQ + 4;                       // 84
  static constexpr size_t PAGE = SPINE + 2;
  static constexpr size_t PAGES = PAGE + 2;
  static constexpr size_t PARAGRAPH = PAGES + 2;
  static constexpr size_t DEVICE = PARAGRAPH + 2;              // 92
  static constexpr size_t XPATH_LENGTH = DEVICE + MAX_DEVICE;  // 124
  static constexpr size_t XPATH = XPATH_LENGTH + 2;            // 126
  static constexpr size_t CRC = SLOT_SIZE - 4;                 // 380
};
static_assert(Layout::XPATH + MAX_XPATH <= Layout::CRC, "parked slot overflow");

struct SlotSummary {
  uint8_t hashes[MAX_HASHES][16]{};
  uint8_t hashCount = 0;
  int64_t timestamp = 0;

  bool matches(const uint8_t (&id)[16]) const {
    for (uint8_t i = 0; i < hashCount; ++i)
      if (memcmp(hashes[i], id, 16) == 0) return true;
    return false;
  }
};

int hexDigit(const char value) {
  if (value >= '0' && value <= '9') return value - '0';
  if (value >= 'a' && value <= 'f') return value - 'a' + 10;
  if (value >= 'A' && value <= 'F') return value - 'A' + 10;
  return -1;
}

bool parseHex(const std::string_view hex, uint8_t (&out)[16]) {
  if (hex.size() != 32) return false;
  for (size_t i = 0; i < 16; ++i) {
    const int high = hexDigit(hex[i * 2]);
    const int low = hexDigit(hex[i * 2 + 1]);
    if (high < 0 || low < 0) return false;
    out[i] = static_cast<uint8_t>((high << 4) | low);
  }
  return true;
}

bool parseHex(const std::string& hex, uint8_t (&out)[16]) { return parseHex(std::string_view(hex), out); }

void encode(const KOReaderProgressChangeView& change, const uint8_t (&hashes)[MAX_HASHES][16],
            const uint8_t hashCount, uint8_t* slot) {
  memset(slot, 0, SLOT_SIZE);
  slot[Layout::VERSION] = SLOT_VERSION;
  slot[Layout::HASH_COUNT] = hashCount;
  slot[Layout::FLAGS] = change.position ? 1 : 0;
  memcpy(slot + Layout::HASHES, hashes, sizeof(hashes));
  memcpy(slot + Layout::PERCENTAGE, &change.percentage, sizeof(change.percentage));
  memcpy(slot + Layout::TIMESTAMP, &change.timestamp, sizeof(change.timestamp));
  if (change.position) {
    const auto& position = *change.position;
    memcpy(slot + Layout::PCTQ, &position.pctQ, sizeof(position.pctQ));
    memcpy(slot + Layout::SPINE, &position.spineIndex, sizeof(position.spineIndex));
    memcpy(slot + Layout::PAGE, &position.pageNumber, sizeof(position.pageNumber));
    const uint16_t pages = position.totalPages ? position.totalPages : 1;
    memcpy(slot + Layout::PAGES, &pages, sizeof(pages));
    const uint16_t paragraph = position.paragraphIndex.value_or(0);
    memcpy(slot + Layout::PARAGRAPH, &paragraph, sizeof(paragraph));
  } else {
    const uint16_t pages = 1;
    memcpy(slot + Layout::PAGES, &pages, sizeof(pages));
  }
  const size_t deviceLength = change.device.size() < MAX_DEVICE ? change.device.size() : MAX_DEVICE;
  if (deviceLength) memcpy(slot + Layout::DEVICE, change.device.data(), deviceLength);
  const auto xpathLength = static_cast<uint16_t>(change.progress.size());
  memcpy(slot + Layout::XPATH_LENGTH, &xpathLength, sizeof(xpathLength));
  if (xpathLength) memcpy(slot + Layout::XPATH, change.progress.data(), xpathLength);
  const uint32_t crc = SyncFiles::crc(slot, Layout::CRC, 0);
  memcpy(slot + Layout::CRC, &crc, sizeof(crc));
}

// False for an empty, torn or unknown slot.
bool decode(const uint8_t* slot, Entry& entry) {
  uint32_t crc = 0;
  memcpy(&crc, slot + Layout::CRC, 4);
  if (slot[Layout::VERSION] != SLOT_VERSION || crc != SyncFiles::crc(slot, Layout::CRC, 0) ||
      slot[Layout::HASH_COUNT] > MAX_HASHES)
    return false;
  entry = {};
  entry.hashCount = slot[Layout::HASH_COUNT];
  entry.hasRich = slot[Layout::FLAGS] & 1;
  memcpy(entry.hashes, slot + Layout::HASHES, sizeof(entry.hashes));
  memcpy(&entry.percentage, slot + Layout::PERCENTAGE, 4);
  memcpy(&entry.timestamp, slot + Layout::TIMESTAMP, 8);
  memcpy(&entry.pctQ, slot + Layout::PCTQ, 4);
  memcpy(&entry.spine, slot + Layout::SPINE, 2);
  memcpy(&entry.page, slot + Layout::PAGE, 2);
  memcpy(&entry.pages, slot + Layout::PAGES, 2);
  memcpy(&entry.paragraph, slot + Layout::PARAGRAPH, 2);
  memcpy(entry.device, slot + Layout::DEVICE, MAX_DEVICE);
  entry.device[MAX_DEVICE] = '\0';
  uint16_t xpathLength = 0;
  memcpy(&xpathLength, slot + Layout::XPATH_LENGTH, 2);
  if (xpathLength > MAX_XPATH) return false;
  entry.xpath.assign(reinterpret_cast<const char*>(slot + Layout::XPATH), xpathLength);
  return true;
}

bool decodeSummary(const uint8_t* slot, SlotSummary& summary) {
  uint32_t crc = 0;
  memcpy(&crc, slot + Layout::CRC, sizeof(crc));
  if (slot[Layout::VERSION] != SLOT_VERSION || crc != SyncFiles::crc(slot, Layout::CRC, 0) ||
      slot[Layout::HASH_COUNT] == 0 || slot[Layout::HASH_COUNT] > MAX_HASHES)
    return false;
  summary = {};
  summary.hashCount = slot[Layout::HASH_COUNT];
  memcpy(summary.hashes, slot + Layout::HASHES, sizeof(summary.hashes));
  memcpy(&summary.timestamp, slot + Layout::TIMESTAMP, sizeof(summary.timestamp));
  return true;
}

// Reads every slot once; `visit(index, valid, entry)` returns false to stop.
template <typename Visit>
bool forEachSlot(Visit visit) {
  HalFile file;
  if (!Storage.exists(PATH)) return true;
  if (!Storage.openFileForRead("SYNC", PATH, file)) return false;
  auto slot = makeUniqueNoThrow<uint8_t[]>(SLOT_SIZE);
  if (!slot) {
    file.close();
    return false;
  }
  Entry entry;
  for (uint32_t index = 0; file.read(slot.get(), SLOT_SIZE) == static_cast<int>(SLOT_SIZE); ++index) {
    const bool valid = decode(slot.get(), entry);
    if (!visit(index, valid, entry)) break;
  }
  file.close();
  return true;
}

// Read only the index fields for scans that do not need the saved position.
// This avoids allocating a std::string for every occupied slot while parking,
// removing or checking the bounded queue.
template <typename Visit>
bool forEachSummary(Visit visit) {
  HalFile file;
  if (!Storage.exists(PATH)) return true;
  if (!Storage.openFileForRead("SYNC", PATH, file)) return false;
  auto slot = makeUniqueNoThrow<uint8_t[]>(SLOT_SIZE);
  if (!slot) {
    file.close();
    return false;
  }
  SlotSummary summary;
  for (uint32_t index = 0; file.read(slot.get(), SLOT_SIZE) == static_cast<int>(SLOT_SIZE); ++index) {
    const bool valid = decodeSummary(slot.get(), summary);
    if (!visit(index, valid, summary)) break;
  }
  file.close();
  return true;
}

bool writeSlot(const uint32_t index, const uint8_t* slot) {
  // The slot file is created on first use; an in-place write never moves the others.
  HalFile file = Storage.open(PATH, O_RDWR | O_CREAT);
  if (!file) {
    LOG_ERR("SYNC", "Cannot open parked positions");
    return false;
  }
  const bool ok = file.seekSet(static_cast<size_t>(index) * SLOT_SIZE) && file.write(slot, SLOT_SIZE) == SLOT_SIZE;
  file.close();
  if (!ok) LOG_ERR("SYNC", "Cannot write parked position slot %u", static_cast<unsigned>(index));
  return ok;
}

// Zeroes every slot whose bit is set in `mask`.
bool clearSlots(const uint32_t mask) {
  if (!mask) return true;
  auto slot = makeUniqueNoThrow<uint8_t[]>(SLOT_SIZE);  // all zero: an empty slot
  if (!slot) return false;
  bool ok = true;
  for (uint32_t index = 0; index < 32; ++index)
    if (mask & (1u << index)) ok &= writeSlot(index, slot.get());
  return ok;
}

bool sharesHashes(const SlotSummary& entry, const uint8_t (&hashes)[MAX_HASHES][16], const uint8_t hashCount) {
  for (uint8_t i = 0; i < entry.hashCount; ++i)
    for (uint8_t j = 0; j < hashCount; ++j)
      if (memcmp(entry.hashes[i], hashes[j], 16) == 0) return true;
  return false;
}
}  // namespace

bool Entry::matches(const uint8_t (&id)[16]) const {
  for (uint8_t i = 0; i < hashCount; ++i)
    if (memcmp(hashes[i], id, 16) == 0) return true;
  return false;
}

KOReaderProgress Entry::toProgress(const std::string& document) const {
  KOReaderProgress progress{};
  progress.document = document;
  progress.progress = xpath;
  progress.percentage = percentage;
  progress.device = device;
  progress.timestamp = timestamp;
  if (hasRich) {
    KOReaderRichPosition rich;
    rich.pctQ = pctQ;
    rich.spineIndex = spine;
    rich.pageNumber = page;
    rich.totalPages = pages ? pages : 1;
    if (paragraph) rich.paragraphIndex = paragraph;
    rich.xpath = xpath;
    progress.position = std::move(rich);
  }
  return progress;
}

bool park(const KOReaderProgressChange& change) {
  KOReaderProgressChangeView view;
  view.document = change.document;
  view.aliasCount = change.aliasCount > KOReaderProgressChangeView::MAX_ALIASES
                        ? KOReaderProgressChangeView::MAX_ALIASES
                        : change.aliasCount;
  for (uint8_t i = 0; i < view.aliasCount; ++i) view.aliases[i] = change.aliases[i];
  view.percentage = change.percentage;
  view.progress = change.progress;
  view.device = change.device;
  view.timestamp = change.timestamp;
  if (change.position) {
    KOReaderRichPositionView position;
    position.pctQ = change.position->pctQ;
    position.spineIndex = change.position->spineIndex;
    position.pageNumber = change.position->pageNumber;
    position.totalPages = change.position->totalPages;
    position.paragraphIndex = change.position->paragraphIndex;
    position.xpath = change.position->xpath;
    view.position = position;
  }
  return park(view, true);
}

bool canRepresent(const KOReaderProgressChangeView& change) {
  if (change.progress.size() > MAX_XPATH || !std::isfinite(change.percentage) || change.percentage < 0.0f ||
      change.percentage > 1.0f || change.timestamp <= 0 || change.aliasCount > KOReaderProgressChangeView::MAX_ALIASES)
    return false;
  uint8_t hashes[MAX_HASHES][16]{};
  if (!parseHex(change.document, hashes[0])) return false;
  uint8_t hashCount = 1;
  for (uint8_t i = 0; i < change.aliasCount; ++i) {
    uint8_t alias[16];
    if (!parseHex(change.aliases[i], alias)) return false;
    bool duplicate = false;
    for (uint8_t j = 0; j < hashCount; ++j) duplicate |= memcmp(hashes[j], alias, sizeof(alias)) == 0;
    if (duplicate) continue;
    if (hashCount >= MAX_HASHES) return false;
    memcpy(hashes[hashCount++], alias, sizeof(alias));
  }
  return true;
}

bool park(const KOReaderProgressChangeView& change, const bool allowEviction, bool* queueFull) {
  if (queueFull) *queueFull = false;
  // A caller must not advance the feed cursor if a position cannot be kept.
  if (!canRepresent(change)) {
    LOG_ERR("SYNC", "Progress change exceeds the parked-slot contract");
    return false;
  }
  uint8_t hashes[MAX_HASHES][16]{};
  if (!parseHex(change.document, hashes[0])) return false;
  uint8_t hashCount = 1;
  for (uint8_t i = 0; i < change.aliasCount; ++i) {
    uint8_t alias[16];
    if (!parseHex(change.aliases[i], alias)) return false;
    bool duplicate = false;
    for (uint8_t j = 0; j < hashCount; ++j) duplicate |= memcmp(hashes[j], alias, sizeof(alias)) == 0;
    if (!duplicate) memcpy(hashes[hashCount++], alias, sizeof(alias));
  }
  // Same document: replace in place. Otherwise the first empty slot, else the
  // oldest entry (most parked books are not on this reader and never clear).
  // A merged document can share hashes with several older slots; the first is
  // replaced and the rest cleared, so no stale copy outlives it.
  int32_t target = -1;
  int32_t emptySlot = -1;
  int32_t oldest = -1;
  int64_t oldestTimestamp = INT64_MAX;
  uint32_t slots = 0;
  uint32_t duplicates = 0;  // bit per slot index (MAX_ENTRIES <= 32)
  bool incomingIsOlder = false;
  // Compile-time bound protects the duplicate bitmask.
  // cppcheck-suppress knownConditionTrueFalse
  static_assert(MAX_ENTRIES <= 32, "duplicate mask");
  const bool scanned = forEachSummary([&](const uint32_t index, const bool valid, const SlotSummary& stored) {
    ++slots;
    if (!valid) {
      if (emptySlot < 0) emptySlot = static_cast<int32_t>(index);
      return true;
    }
    if (sharesHashes(stored, hashes, hashCount)) {
      if (change.timestamp < stored.timestamp) incomingIsOlder = true;
      if (target < 0)
        target = static_cast<int32_t>(index);
      else if (index < 32)
        duplicates |= 1u << index;
      return true;
    }
    if (stored.timestamp < oldestTimestamp) {
      oldestTimestamp = stored.timestamp;
      oldest = static_cast<int32_t>(index);
    }
    return true;
  });
  // A replayed or delayed page cannot roll back a newer parked position.
  if (!scanned || incomingIsOlder) return !scanned ? false : true;
  if (target < 0) target = emptySlot;
  if (target < 0 && slots < MAX_ENTRIES) target = static_cast<int32_t>(slots);
  if (target < 0) {
    if (!allowEviction) {
      if (queueFull) *queueFull = true;
      LOG_ERR("SYNC", "Parked position queue full; retaining feed cursor for retry");
      return false;
    }
    target = oldest;
    LOG_INF("SYNC", "Parked positions full; evicting the oldest");
  }
  auto slot = makeUniqueNoThrow<uint8_t[]>(SLOT_SIZE);
  if (!slot) return false;
  encode(change, hashes, hashCount, slot.get());
  if (!writeSlot(static_cast<uint32_t>(target), slot.get())) return false;
  return clearSlots(duplicates);
}

bool find(const uint8_t (&id)[16], Entry& out) {
  bool found = false;
  const bool scanned = forEachSlot([&](uint32_t, const bool valid, const Entry& stored) {
    if (!valid || !stored.matches(id)) return true;
    out = stored;
    found = true;
    return false;
  });
  return scanned && found;
}

bool find(const std::string& hexId, Entry& out) {
  uint8_t id[16];
  return parseHex(hexId, id) && find(id, out);
}

bool remove(const std::string& hexId) {
  uint8_t id[16];
  if (!parseHex(hexId, id)) return false;
  uint32_t matches = 0;
  uint32_t others = 0;
  if (!forEachSummary([&](const uint32_t slotIndex, const bool valid, const SlotSummary& stored) {
    if (valid && stored.matches(id) && slotIndex < 32)
      matches |= 1u << slotIndex;
    else if (valid)
      ++others;
    return true;
  })) return false;
  // The last entry gone: drop the file, so book open stops at a missing file
  // instead of reading 32 empty slots.
  if (matches && others == 0) {
    clear();
    return !Storage.exists(PATH);
  }
  return clearSlots(matches);
}

bool empty() {
  bool any = false;
  const bool scanned = forEachSummary([&](uint32_t, const bool valid, const SlotSummary&) {
    any = valid;
    return !any;
  });
  return scanned && !any;
}

void clear() {
  if (Storage.exists(PATH)) Storage.remove(PATH);
}
}  // namespace SyncParked
