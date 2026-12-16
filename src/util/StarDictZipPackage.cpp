#include "StarDictZipPackage.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <string_view>

namespace StarDictZipPackage {
namespace {
constexpr uint32_t kEocd = 0x06054b50;
constexpr uint32_t kCentral = 0x02014b50;
constexpr uint32_t kLocal = 0x04034b50;
constexpr size_t kEocdMin = 22;
constexpr size_t kZipTailMax = 22 + 65535;

uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8)); }
uint32_t u32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

bool safeId(const char* value) {
  if (!value || !*value || std::strlen(value) >= 49) return false;
  for (const unsigned char c : std::string_view(value)) {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

bool safeStem(const char* value, const size_t length) {
  if (!length || length > kMaxNameBytes) return false;
  for (size_t i = 0; i < length; ++i) {
    const unsigned char c = static_cast<unsigned char>(value[i]);
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
      return false;
  }
  return true;
}

constexpr std::array<uint32_t, 256> makeCrcTable() {
  std::array<uint32_t, 256> table{};
  for (uint32_t i = 0; i < table.size(); ++i) {
    uint32_t crc = i;
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    table[i] = crc;
  }
  return table;
}
constexpr auto kCrcTable = makeCrcTable();

uint32_t crcStep(uint32_t crc, const uint8_t* data, const size_t length) {
  for (size_t i = 0; i < length; ++i) {
    crc = kCrcTable[(crc ^ data[i]) & 0xffu] ^ (crc >> 8);
  }
  return crc;
}

bool sameAsciiNoCase(const char* a, const char* b) {
  while (*a && *b) {
    char x = *a++, y = *b++;
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + ('a' - 'A'));
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + ('a' - 'A'));
    if (x != y) return false;
  }
  return *a == *b;
}

bool findEocd(ArchiveReader& archive, uint64_t& offset, uint8_t record[kEocdMin]) {
  const uint64_t size = archive.size();
  if (size < kEocdMin || size > kMaxArchiveBytes) return false;
  const uint64_t start = size > kZipTailMax ? size - kZipTailMax : 0;
  uint8_t chunk[kIoChunkBytes + 3];
  for (uint64_t pos = start; pos < size;) {
    const size_t count = static_cast<size_t>(std::min<uint64_t>(kIoChunkBytes, size - pos));
    if (!archive.readAt(pos, chunk, count)) return false;
    for (size_t i = count; i-- > 0;) {
      if (i + 4 > count || u32(chunk + i) != kEocd) continue;
      const uint64_t candidate = pos + i;
      if (candidate + kEocdMin > size) continue;
      if (!archive.readAt(candidate, record, kEocdMin)) return false;
      const uint16_t comment = u16(record + 20);
      if (candidate + kEocdMin + comment == size) {
        offset = candidate;
        return true;
      }
    }
    if (pos + count >= size) break;
    pos += count > 3 ? count - 3 : count;
  }
  return false;
}

bool memberName(Plan& plan, Member& member) {
  const size_t nameLength = std::strlen(member.name);
  const char* extension = nullptr;
  if (nameLength > 8 && std::strcmp(member.name + nameLength - 8, ".dict.dz") == 0) {
    extension = member.name + nameLength - 8;
  } else {
    extension = std::strrchr(member.name, '.');
  }
  if (!extension || extension == member.name) return false;
  const size_t stemLength = static_cast<size_t>(extension - member.name);
  if (!safeStem(member.name, stemLength)) return false;
  if (plan.stem[0] == '\0') {
    std::memcpy(plan.stem, member.name, stemLength);
    plan.stem[stemLength] = '\0';
  } else if (std::strlen(plan.stem) != stemLength || std::memcmp(plan.stem, member.name, stemLength) != 0) {
    return false;
  }

  if (std::strcmp(extension, ".idx") == 0) {
    if (plan.indexMember != 0xff || member.size == 0 || member.size > kMaxIndexBytes) return false;
    plan.indexMember = static_cast<uint8_t>(&member - plan.members);
  } else if (std::strcmp(extension, ".dict") == 0 || std::strcmp(extension, ".dict.dz") == 0) {
    if (plan.dataMember != 0xff) return false;
    plan.dataMember = static_cast<uint8_t>(&member - plan.members);
  } else if (std::strcmp(extension, ".ifo") == 0) {
    if (plan.infoMember != 0xff || member.size == 0 || member.size > kMaxInfoBytes) return false;
    plan.infoMember = static_cast<uint8_t>(&member - plan.members);
  } else if (std::strcmp(extension, ".syn") == 0) {
    if (plan.synonymMember != 0xff || member.size == 0 || member.size > kMaxSynonymBytes) return false;
    plan.synonymMember = static_cast<uint8_t>(&member - plan.members);
  } else {
    return false;
  }
  return true;
}

bool parseArchive(ArchiveReader& archive, Plan& plan) {
  uint8_t eocd[kEocdMin];
  uint64_t eocdOffset = 0;
  if (!findEocd(archive, eocdOffset, eocd)) return false;
  if (u16(eocd + 4) != 0 || u16(eocd + 6) != 0 || u16(eocd + 8) != u16(eocd + 10)) return false;
  const uint16_t count = u16(eocd + 10);
  const uint32_t centralSize = u32(eocd + 12);
  const uint32_t centralOffset = u32(eocd + 16);
  if (count < 3 || count > kMaxFiles || count == 0xffff || centralSize == 0xffffffffu || centralOffset == 0xffffffffu ||
      static_cast<uint64_t>(centralOffset) + centralSize != eocdOffset)
    return false;

  plan.memberCount = static_cast<uint8_t>(count);
  uint64_t cursor = centralOffset;
  uint64_t totalUncompressed = 0;
  for (size_t i = 0; i < count; ++i) {
    uint8_t header[46];
    if (cursor + sizeof(header) > eocdOffset || !archive.readAt(cursor, header, sizeof(header)) ||
        u32(header) != kCentral)
      return false;
    const uint16_t flags = u16(header + 8);
    const uint16_t method = u16(header + 10);
    const uint32_t crc = u32(header + 16);
    const uint32_t compressed = u32(header + 20);
    const uint32_t uncompressed = u32(header + 24);
    const uint16_t nameLength = u16(header + 28);
    const uint16_t extraLength = u16(header + 30);
    const uint16_t commentLength = u16(header + 32);
    const uint16_t disk = u16(header + 34);
    const uint32_t external = u32(header + 38);
    const uint32_t localOffset = u32(header + 42);
    if (flags != 0 || method != 0 || compressed != uncompressed || disk != 0 || !nameLength || u16(header + 6) > 20 ||
        nameLength > kMaxNameBytes || extraLength != 0 || commentLength != 0 || compressed == 0xffffffffu ||
        uncompressed == 0xffffffffu || localOffset == 0xffffffffu || localOffset >= centralOffset)
      return false;
    const uint32_t fileType = (external >> 16) & 0170000u;
    if (fileType != 0 && fileType != 0100000u) return false;  // Reject directories, links and special files.
    Member& member = plan.members[i];
    if (!archive.readAt(cursor + sizeof(header), member.name, nameLength)) return false;
    member.name[nameLength] = '\0';
    if (std::strchr(member.name, '/') || std::strchr(member.name, '\\') || std::strchr(member.name, ':')) return false;
    for (size_t j = 0; j < nameLength; ++j) {
      const unsigned char c = static_cast<unsigned char>(member.name[j]);
      if (c < 0x21 || c > 0x7e) return false;
    }
    for (size_t prior = 0; prior < i; ++prior)
      if (sameAsciiNoCase(plan.members[prior].name, member.name)) return false;
    member.size = uncompressed;
    member.crc32 = crc;
    member.localOffset = localOffset;
    if (member.size > kMaxArchiveBytes - totalUncompressed) return false;
    totalUncompressed += member.size;
    cursor += sizeof(header) + nameLength;
    if (!memberName(plan, member)) return false;

    uint8_t local[30];
    if (!archive.readAt(localOffset, local, sizeof(local)) || u32(local) != kLocal || u16(local + 4) > 20 ||
        u16(local + 6) != flags || u16(local + 8) != method || u32(local + 14) != crc ||
        u32(local + 18) != compressed || u32(local + 22) != uncompressed || u16(local + 26) != nameLength ||
        u16(local + 28) != 0)
      return false;
    char localName[kMaxNameBytes + 1];
    if (!archive.readAt(static_cast<uint64_t>(localOffset) + sizeof(local), localName, nameLength)) return false;
    localName[nameLength] = '\0';
    if (std::strcmp(localName, member.name) != 0) return false;
    const uint64_t dataOffset = static_cast<uint64_t>(localOffset) + sizeof(local) + nameLength;
    if (dataOffset + member.size > centralOffset || dataOffset + member.size > UINT32_MAX) return false;
    member.dataOffset = static_cast<uint32_t>(dataOffset);
  }
  if (cursor != eocdOffset || plan.indexMember == 0xff || plan.dataMember == 0xff || plan.infoMember == 0xff)
    return false;
  // Prevent overlapping local entries or entries aliased into headers.
  for (size_t i = 0; i < count; ++i) {
    const uint64_t end = static_cast<uint64_t>(plan.members[i].dataOffset) + plan.members[i].size;
    for (size_t j = 0; j < i; ++j) {
      const uint64_t otherStart = plan.members[j].localOffset;
      const uint64_t otherEnd = static_cast<uint64_t>(plan.members[j].dataOffset) + plan.members[j].size;
      if (plan.members[i].localOffset < otherEnd && otherStart < end) return false;
    }
  }
  return true;
}

Result rollback(InstallStore& store, const Plan& plan, const Result originalResult) {
  return store.rollback(plan) ? originalResult : Result::StorageError;
}

}  // namespace

Result install(ArchiveReader& archive, InstallStore& store, const char* id, const ProgressFn progress,
               void* progressContext) {
  if (!safeId(id)) return Result::InvalidId;
  Plan plan;
  std::memcpy(plan.id, id, std::strlen(id) + 1);
  if (!parseArchive(archive, plan)) return Result::InvalidArchive;
  if (store.targetExists(id)) return Result::TargetExists;
  if (!store.begin(plan)) return rollback(store, plan, Result::StorageError);
  uint8_t buffer[kIoChunkBytes];
  uint64_t completedBytes = 0;
  uint64_t totalBytes = 0;
  for (size_t i = 0; i < plan.memberCount; ++i) totalBytes += plan.members[i].size;
  if (progress && !progress(progressContext, 0, totalBytes)) {
    return rollback(store, plan, Result::Canceled);
  }
  for (size_t i = 0; i < plan.memberCount; ++i) {
    const Member& member = plan.members[i];
    if (!store.openMember(member)) {
      return rollback(store, plan, Result::StorageError);
    }
    uint32_t crc = 0xffffffffu;
    uint32_t remaining = member.size;
    uint64_t offset = member.dataOffset;
    while (remaining) {
      const size_t length = std::min<size_t>(sizeof(buffer), remaining);
      if (!archive.readAt(offset, buffer, length) || !store.write(buffer, length)) {
        return rollback(store, plan, Result::StorageError);
      }
      crc = crcStep(crc, buffer, length);
      remaining -= static_cast<uint32_t>(length);
      offset += length;
      completedBytes += length;
      if (progress && !progress(progressContext, completedBytes, totalBytes)) {
        return rollback(store, plan, Result::Canceled);
      }
    }
    if (~crc != member.crc32 || !store.finishMember(member)) {
      return rollback(store, plan, Result::InvalidArchive);
    }
  }
  if (!store.validate(plan)) {
    return rollback(store, plan, Result::InvalidDictionary);
  }
  if (!archive.finish()) {
    return rollback(store, plan, Result::StorageError);
  }
  if (!store.publish(plan)) {
    return rollback(store, plan, Result::StorageError);
  }
  return Result::Installed;
}

}  // namespace StarDictZipPackage
