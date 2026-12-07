#include "SpineShelfPlanner.h"

#include <algorithm>
#include <cstring>

namespace SpineShelfPlanner {
namespace {

constexpr int kShelfInset = 2;

bool isCoverFace(const Book& book) {
  switch (book.appearance) {
    case Appearance::SpinesAndCovers:
      // Key-based composition remains stable when the selected page changes.
      return (stableHash(book) & 0x03u) == 0u;
    case Appearance::CoversOnly:
      return true;
    case Appearance::AllSpines:
    default:
      return false;
  }
}

bool isContinuation(const unsigned char byte) { return (byte & 0xC0u) == 0x80u; }

size_t sequenceLength(const unsigned char lead) {
  if (lead < 0x80u) return 1;
  if (lead >= 0xC2u && lead <= 0xDFu) return 2;
  if (lead >= 0xE0u && lead <= 0xEFu) return 3;
  if (lead >= 0xF0u && lead <= 0xF4u) return 4;
  return 0;
}

bool validSequence(const char* text, const size_t length) {
  if (text == nullptr || length == 0) return false;
  const auto* bytes = reinterpret_cast<const unsigned char*>(text);
  if (length == 1) return bytes[0] < 0x80u;
  for (size_t i = 1; i < length; ++i) {
    if (!isContinuation(bytes[i])) return false;
  }
  // Reject overlong encodings, UTF-16 surrogate values, and codepoints above
  // Unicode's scalar range while keeping this helper allocation-free.
  if (length == 2 && bytes[0] < 0xC2u) return false;
  if (length == 3 && bytes[0] == 0xE0u && bytes[1] < 0xA0u) return false;
  if (length == 3 && bytes[0] == 0xEDu && bytes[1] >= 0xA0u) return false;
  if (length == 4 && bytes[0] == 0xF0u && bytes[1] < 0x90u) return false;
  if (length == 4 && bytes[0] == 0xF4u && bytes[1] >= 0x90u) return false;
  return true;
}

bool validUtf8Text(const char* text) {
  if (text == nullptr || *text == '\0') return false;
  size_t offset = 0;
  while (text[offset] != '\0') {
    const size_t length = sequenceLength(reinterpret_cast<const unsigned char*>(text + offset)[0]);
    if (!validSequence(text + offset, length)) return false;
    offset += length;
  }
  return true;
}

bool copyFilenameStem(char* output, const size_t outputCapacity, const char* key) {
  if (output == nullptr || outputCapacity == 0 || key == nullptr || *key == '\0') return false;
  output[0] = '\0';

  const char* start = key;
  for (const char* cursor = key; *cursor != '\0'; ++cursor) {
    if (*cursor == '/' || *cursor == '\\') start = cursor + 1;
  }
  const char* end = start;
  const char* lastDot = nullptr;
  for (const char* cursor = start; *cursor != '\0'; ++cursor) {
    if (*cursor == '.') lastDot = cursor;
    end = cursor + 1;
  }
  if (lastDot != nullptr && lastDot != start) end = lastDot;
  if (end <= start) return false;

  const size_t length = static_cast<size_t>(end - start);
  if (length >= outputCapacity) return false;
  std::memcpy(output, start, length);
  output[length] = '\0';
  return validUtf8Text(output);
}

size_t pageCountFor(const Book* books, const size_t bookCount, const Rect& bounds) {
  if (books == nullptr || bookCount == 0) return 0;
  const size_t count = std::min(bookCount, MAX_BOOKS);
  size_t start = 0;
  size_t pages = 0;
  while (start < count && pages < MAX_BOOKS) {
    const Page page = [&] {
      Page result{};
      result.firstIndex = start;
      const int left = bounds.x + kShelfInset;
      const int right = std::max(left + 1, bounds.x + bounds.width - kShelfInset);
      const int bottom = bounds.y + std::max(1, bounds.height - SHELF_BOTTOM_GAP);
      int cursor = left;
      for (size_t index = start; index < count && result.itemCount < MAX_BOOKS; ++index) {
        const int remaining = right - cursor;
        int width = bookWidth(books[index], bounds);
        if (result.itemCount > 0 && width > remaining) break;
        if (result.itemCount == 0) width = std::max(1, std::min(width, remaining));
        if (width <= 0) break;
        const int height = bookHeight(books[index], bounds);
        result.slots[result.itemCount] = Slot{index, Rect{cursor, bottom - height, width, height}};
        ++result.itemCount;
        cursor += width + BOOK_GAP;
      }
      return result;
    }();
    if (page.itemCount == 0) break;
    start += page.itemCount;
    ++pages;
  }
  return pages;
}

Page pageAtStart(const Book* books, const size_t bookCount, const size_t start, const Rect& bounds) {
  Page result{};
  result.firstIndex = std::min(start, std::min(bookCount, MAX_BOOKS));
  if (books == nullptr || bookCount == 0 || start >= std::min(bookCount, MAX_BOOKS)) return result;

  const size_t count = std::min(bookCount, MAX_BOOKS);
  const int left = bounds.x + kShelfInset;
  const int right = std::max(left + 1, bounds.x + bounds.width - kShelfInset);
  const int bottom = bounds.y + std::max(1, bounds.height - SHELF_BOTTOM_GAP);
  int cursor = left;
  for (size_t index = start; index < count && result.itemCount < MAX_BOOKS; ++index) {
    const int remaining = right - cursor;
    int width = bookWidth(books[index], bounds);
    if (result.itemCount > 0 && width > remaining) break;
    if (result.itemCount == 0) width = std::max(1, std::min(width, remaining));
    if (width <= 0) break;
    const int height = bookHeight(books[index], bounds);
    result.slots[result.itemCount] =
        Slot{index, Rect{cursor, bottom - height, width, height}, isCoverFace(books[index])};
    ++result.itemCount;
    cursor += width + BOOK_GAP;
  }

  // The plant is decoration only: choose a deterministic page-dependent
  // subset, then place it inside the largest already-empty shelf gap.
  const uint32_t seed = stableHash(books[start], start);
  if ((seed & 0x03u) == 0u && result.itemCount > 0) {
    int largestGapLeft = left;
    int largestGapRight = result.slots[0].rect.x;
    for (size_t slot = 1; slot < result.itemCount; ++slot) {
      const int gapLeft = result.slots[slot - 1].rect.x + result.slots[slot - 1].rect.width;
      const int gapRight = result.slots[slot].rect.x;
      if (gapRight - gapLeft > largestGapRight - largestGapLeft) {
        largestGapLeft = gapLeft;
        largestGapRight = gapRight;
      }
    }
    const int trailingLeft = result.slots[result.itemCount - 1].rect.x + result.slots[result.itemCount - 1].rect.width;
    const int trailingRight = right;
    if (trailingRight - trailingLeft > largestGapRight - largestGapLeft) {
      largestGapLeft = trailingLeft;
      largestGapRight = trailingRight;
    }

    constexpr int plantWidth = 24;
    const int plantHeight = std::min(34, std::max(18, bounds.height / 4));
    if (largestGapRight - largestGapLeft >= plantWidth + 8 && plantHeight + SHELF_BOTTOM_GAP < bounds.height) {
      const int plantX = largestGapLeft + (largestGapRight - largestGapLeft - plantWidth) / 2;
      result.plant = Plant{true, Rect{plantX, bottom - plantHeight, plantWidth, plantHeight}, seed};
    }
  }

  if (result.itemCount > 0 && isBookish(books[start])) {
    const int groupLeft = result.slots[0].rect.x;
    const int groupRight = result.slots[result.itemCount - 1].rect.x + result.slots[result.itemCount - 1].rect.width;
    const int bookendHeight = std::min(24, std::max(16, bounds.height / 5));
    const int bookendY = bottom - bookendHeight;
    const int leftGap = groupLeft - left;
    const int rightGap = right - groupRight;
    const bool leftFits = leftGap >= 18 && bookendHeight + SHELF_BOTTOM_GAP <= bounds.height;
    const bool rightFits = rightGap >= 18 && bookendHeight + SHELF_BOTTOM_GAP <= bounds.height;
    const Rect leftBookend{groupLeft - 12, bookendY, 10, bookendHeight};
    const Rect rightBookend{groupRight + 2, bookendY, 10, bookendHeight};
    const auto overlapsPlant = [&](const Rect& rect) {
      return result.plant.visible && rect.x < result.plant.rect.x + result.plant.rect.width &&
             rect.x + rect.width > result.plant.rect.x;
    };
    const bool chooseBoth = leftFits && rightFits && (seed & 0x03u) == 0u;
    if (leftFits && !overlapsPlant(leftBookend) && (chooseBoth || !rightFits || (seed & 1u) == 0u)) {
      result.bookends[0] = Bookend{true, leftBookend};
    }
    if (rightFits && !overlapsPlant(rightBookend) && (chooseBoth || !leftFits || (seed & 1u) != 0u)) {
      result.bookends[1] = Bookend{true, rightBookend};
    }
  }

  // Center the complete visible composition after optional decoration is
  // known.  The shifted rectangles are the planner's final hit/render data;
  // there is no render-only offset that can desynchronize interaction.
  int occupiedLeft = result.slots[0].rect.x;
  int occupiedRight = result.slots[result.itemCount - 1].rect.x + result.slots[result.itemCount - 1].rect.width;
  if (result.plant.visible) {
    occupiedLeft = std::min(occupiedLeft, result.plant.rect.x);
    occupiedRight = std::max(occupiedRight, result.plant.rect.x + result.plant.rect.width);
  }
  for (const auto& bookend : result.bookends) {
    if (!bookend.visible) continue;
    occupiedLeft = std::min(occupiedLeft, bookend.rect.x);
    occupiedRight = std::max(occupiedRight, bookend.rect.x + bookend.rect.width);
  }
  const int compositionCenter = (occupiedLeft + occupiedRight) / 2;
  const int shelfCenter = (left + right) / 2;
  const int offset = shelfCenter - compositionCenter;
  for (size_t slot = 0; slot < result.itemCount; ++slot) result.slots[slot].rect.x += offset;
  if (result.plant.visible) result.plant.rect.x += offset;
  for (auto& bookend : result.bookends) if (bookend.visible) bookend.rect.x += offset;
  return result;
}

struct TwoRowGeometry {
  int top = 0;
  int height = 0;
  int shelfY = 0;
  int bookTop = 0;
};

TwoRowGeometry twoRowGeometry(const Rect& bounds, const size_t row) {
  const int totalHeight = std::max(60, bounds.height);
  const int rowHeight = std::max(30, (totalHeight - TWO_ROW_ROW_GAP) / 2);
  const int top = bounds.y + static_cast<int>(row) * (rowHeight + TWO_ROW_ROW_GAP);
  const int shelfY = top + rowHeight - TWO_ROW_SHELF_HEIGHT;
  return TwoRowGeometry{top, rowHeight, shelfY, top + 4};
}

int twoRowBookHeight(const Book& book, const Rect& bounds) {
  const int rowHeight = twoRowGeometry(bounds, 0).height;
  const int available = std::max(30, rowHeight - TWO_ROW_SHELF_HEIGHT - 8);
  if (available <= 48) return available;
  const bool bookish = isBookish(book);
  const int lower = std::max(48, available * (bookish ? 70 : 78) / 100);
  const int upper = std::max(lower, available - (bookish ? 1 : 2));
  const int target = available * (bookish ? 84 : 87) / 100;
  const int variation = std::max(bookish ? 5 : 3, available * (bookish ? 10 : 5) / 100);
  const int offset = static_cast<int>((stableHash(book, 17) >> 8) % (variation * 2 + 1)) - variation;
  return std::clamp(target + offset, lower, upper);
}

int twoRowBookWidth(const Book& book, const Rect& bounds) {
  const int available = std::max(1, bounds.width - kShelfInset * 2);
  if (isCoverFace(book)) {
    const int coverWidth = std::max(TWO_ROW_MIN_BOOK_WIDTH, twoRowBookHeight(book, bounds) * 2 / 3);
    return std::min(coverWidth, available);
  }
  const bool bookish = isBookish(book);
  const int minimumWidth = bookish ? TWO_ROW_MIN_BOOK_WIDTH - 2 : TWO_ROW_MIN_BOOK_WIDTH;
  const int maximumWidth = bookish ? TWO_ROW_MAX_BOOK_WIDTH + 4 : TWO_ROW_MAX_BOOK_WIDTH;
  const int width = minimumWidth +
                    static_cast<int>(stableHash(book, 19) % static_cast<uint32_t>(maximumWidth - minimumWidth + 1));
  if (available <= minimumWidth) return available;
  return std::min(width, available);
}

TwoRowPage twoRowPageAtStart(const Book* books, const size_t bookCount, const size_t start, const Rect& bounds) {
  TwoRowPage result{};
  const size_t count = bookCount;
  result.firstIndex = std::min(start, count);
  if (books == nullptr || count == 0 || start >= count) return result;

  const int left = bounds.x + kShelfInset;
  const int right = std::max(left + 1, bounds.x + bounds.width - kShelfInset);
  size_t index = start;
  for (size_t row = 0; row < 2 && index < count; ++row) {
    const auto geometry = twoRowGeometry(bounds, row);
    int cursor = left;
    const size_t rowSlotStart = result.itemCount;
    size_t rowCount = 0;
    while (index < count && result.itemCount < TWO_ROW_SLOT_CAPACITY) {
      const int remaining = right - cursor;
      int width = twoRowBookWidth(books[index], bounds);
      if (rowCount > 0 && width > remaining) break;
      if (rowCount == 0) width = std::max(1, std::min(width, remaining));
      if (width <= 0) break;
      const int height = twoRowBookHeight(books[index], bounds);
      result.slots[result.itemCount] =
          Slot{index, Rect{cursor, geometry.shelfY - height, width, height}, isCoverFace(books[index])};
      ++result.itemCount;
      ++rowCount;
      ++index;
      cursor += width + TWO_ROW_BOOK_GAP;
    }

    if (rowCount == 0) continue;

    // Match the original Spine's balanced composition on each shelf. The
    // final rectangles are shared by rendering and hit-testing, so this is a
    // geometry adjustment rather than a render-only offset.
    const int groupLeft = result.slots[rowSlotStart].rect.x;
    const int groupRight = result.slots[result.itemCount - 1].rect.x +
                           result.slots[result.itemCount - 1].rect.width;
    const int groupCenter = (groupLeft + groupRight) / 2;
    const int shelfCenter = (left + right) / 2;
    const int offset = shelfCenter - groupCenter;
    for (size_t slot = rowSlotStart; slot < result.itemCount; ++slot) {
      result.slots[slot].rect.x += offset;
    }

    // Reuse the original Spine's sparse, deterministic plant idea only when
    // a side gap is genuinely available. It never displaces a book and stays
    // inside the same fixed page record.
    const uint32_t seed = stableHash(books[start + rowSlotStart], row + 29);
    if ((seed & 0x03u) == 0u) {
      const int groupLeftAfter = result.slots[rowSlotStart].rect.x;
      const int groupRightAfter = result.slots[result.itemCount - 1].rect.x +
                                  result.slots[result.itemCount - 1].rect.width;
      const int leftGap = groupLeftAfter - left;
      const int rightGap = right - groupRightAfter;
      const bool useLeft = leftGap >= rightGap;
      const int gap = useLeft ? leftGap : rightGap;
      constexpr int plantWidth = 24;
      const int plantHeight = std::min(28, std::max(16, geometry.height / 4));
      const int availablePlantHeight = geometry.shelfY - geometry.bookTop;
      if (gap >= plantWidth + 8 && availablePlantHeight >= plantHeight) {
        const int plantX = useLeft ? left + (gap - plantWidth) / 2
                                    : groupRightAfter + (gap - plantWidth) / 2;
        result.plants[row] = Plant{true, Rect{plantX, geometry.shelfY - plantHeight, plantWidth, plantHeight}, seed};
      }
    }

    if (rowCount > 0 && isBookish(books[start + rowSlotStart])) {
      const int groupLeftAfter = result.slots[rowSlotStart].rect.x;
      const int groupRightAfter = result.slots[result.itemCount - 1].rect.x +
                                  result.slots[result.itemCount - 1].rect.width;
      const int leftGap = groupLeftAfter - left;
      const int rightGap = right - groupRightAfter;
      const int availableHeight = std::max(0, geometry.shelfY - geometry.bookTop);
      const int bookendHeight = std::min(22, availableHeight);
      const bool leftFits = leftGap >= 18 && bookendHeight >= 14;
      const bool rightFits = rightGap >= 18 && bookendHeight >= 14;
      const auto overlapsPlant = [&](const Rect& rect) {
        const Plant& plant = result.plants[row];
        return plant.visible && rect.x < plant.rect.x + plant.rect.width &&
               rect.x + rect.width > plant.rect.x;
      };
      const bool chooseBoth = leftFits && rightFits && (seed & 0x03u) == 0u;
      const Rect leftBookend{groupLeftAfter - 12, geometry.shelfY - bookendHeight, 10, bookendHeight};
      const Rect rightBookend{groupRightAfter + 2, geometry.shelfY - bookendHeight, 10, bookendHeight};
      if (leftFits && !overlapsPlant(leftBookend) &&
          (chooseBoth || !rightFits || (seed & 1u) == 0u)) {
        result.bookends[row][0] = Bookend{true, leftBookend};
      }
      if (rightFits && !overlapsPlant(rightBookend) &&
          (chooseBoth || !leftFits || (seed & 1u) != 0u)) {
        result.bookends[row][1] = Bookend{true, rightBookend};
      }
    }
  }
  return result;
}

size_t twoRowPageCountFor(const Book* books, const size_t bookCount, const Rect& bounds) {
  const size_t count = bookCount;
  size_t start = 0;
  size_t pages = 0;
  while (start < count && pages < 255) {
    const TwoRowPage page = twoRowPageAtStart(books, count, start, bounds);
    if (page.itemCount == 0) break;
    start += page.itemCount;
    ++pages;
  }
  return pages;
}

struct ThreeRowGeometry {
  int top = 0;
  int height = 0;
  int shelfY = 0;
};

ThreeRowGeometry threeRowGeometry(const Rect& bounds, const size_t row) {
  const int totalHeight = std::max(72, bounds.height);
  const int rowHeight = std::max(22, (totalHeight - THREE_ROW_ROW_GAP * 2) / 3);
  const int top = bounds.y + static_cast<int>(row) * (rowHeight + THREE_ROW_ROW_GAP);
  return ThreeRowGeometry{top, rowHeight, top + rowHeight - THREE_ROW_SHELF_HEIGHT};
}

int threeRowBookHeight(const Book& book, const Rect& bounds) {
  const int available = std::max(20, threeRowGeometry(bounds, 0).height - THREE_ROW_SHELF_HEIGHT - 5);
  const bool bookish = isBookish(book);
  const int lower = std::min(available, std::max(42, available * (bookish ? 66 : 76) / 100));
  const int upper = std::max(lower, available - 1);
  const int target = available * (bookish ? 82 : 87) / 100;
  const int variation = std::max(bookish ? 4 : 2, available * (bookish ? 12 : 4) / 100);
  const int offset = static_cast<int>((stableHash(book, 31) >> 8) % (variation * 2 + 1)) - variation;
  return std::clamp(target + offset, lower, upper);
}

int threeRowBookWidth(const Book& book, const Rect& bounds) {
  const int available = std::max(1, bounds.width - kShelfInset * 2);
  if (isCoverFace(book)) {
    return std::min(available, std::max(THREE_ROW_BOOK_MIN_WIDTH, threeRowBookHeight(book, bounds) * 2 / 3));
  }
  const bool bookish = isBookish(book);
  const int minimumWidth = THREE_ROW_BOOK_MIN_WIDTH;
  const int maximumWidth = bookish ? THREE_ROW_BOOK_MAX_WIDTH + 4 : THREE_ROW_BOOK_MAX_WIDTH;
  if (available <= minimumWidth) return available;
  return std::min(available, minimumWidth + static_cast<int>(
      stableHash(book, 37) % static_cast<uint32_t>(maximumWidth - minimumWidth + 1)));
}

void threeRowPageAtStartInto(const Book* books, const size_t bookCount, const size_t start, const Rect& bounds,
                            ThreeRowPage& result) {
  result = {};
  result.firstIndex = start;
  if (books == nullptr || start >= bookCount) return;

  const int left = bounds.x + kShelfInset;
  const int right = std::max(left + 1, bounds.x + bounds.width - kShelfInset);
  size_t index = start;
  for (size_t row = 0; row < 3 && index < bookCount; ++row) {
    const auto geometry = threeRowGeometry(bounds, row);
    int cursor = left;
    const size_t rowSlotStart = result.itemCount;
    size_t rowCount = 0;
    while (index < bookCount && result.itemCount < THREE_ROW_SLOT_CAPACITY) {
      const int remaining = right - cursor;
      int width = threeRowBookWidth(books[index], bounds);
      if (rowCount > 0 && width > remaining) break;
      if (rowCount == 0) width = std::max(1, std::min(width, remaining));
      if (width <= 0) break;
      const int height = threeRowBookHeight(books[index], bounds);
      result.slots[result.itemCount] =
          Slot{index, Rect{cursor, geometry.shelfY - height, width, height}, isCoverFace(books[index])};
      ++result.itemCount;
      ++rowCount;
      ++index;
      cursor += width + THREE_ROW_BOOK_GAP;
    }
    if (rowCount == 0) continue;

    const int groupLeft = result.slots[rowSlotStart].rect.x;
    const int groupRight = result.slots[result.itemCount - 1].rect.x + result.slots[result.itemCount - 1].rect.width;
    const int offset = (left + right) / 2 - (groupLeft + groupRight) / 2;
    for (size_t slot = rowSlotStart; slot < result.itemCount; ++slot) result.slots[slot].rect.x += offset;

    const uint32_t seed = stableHash(books[start + rowSlotStart], row + 41);
    const int centeredLeft = result.slots[rowSlotStart].rect.x;
    const int centeredRight = result.slots[result.itemCount - 1].rect.x +
                              result.slots[result.itemCount - 1].rect.width;
    const int leftGap = centeredLeft - left;
    const int rightGap = right - centeredRight;
    const int availableHeight = geometry.height - THREE_ROW_SHELF_HEIGHT - 4;
    const int plantHeight = std::min(22, std::max(14, availableHeight / 3));
    if (isBookish(books[start + rowSlotStart]) && (seed & 0x03u) == 0u && availableHeight >= plantHeight &&
        (leftGap >= 28 || rightGap >= 28)) {
      const bool useLeft = leftGap >= rightGap;
      const int gap = useLeft ? leftGap : rightGap;
      const int plantWidth = std::min(24, gap - 6);
      if (plantWidth >= 18) {
        const int plantX = useLeft ? left + (gap - plantWidth) / 2
                                   : centeredRight + (gap - plantWidth) / 2;
        result.plants[row] = Plant{true, Rect{plantX, geometry.shelfY - plantHeight, plantWidth, plantHeight}, seed};
      }
    }

    if (isBookish(books[start + rowSlotStart])) {
      const int top = geometry.top + 3;
      const int bookendHeight = std::min(20, std::max(13, availableHeight));
      const bool leftFits = leftGap >= 18 && geometry.shelfY - bookendHeight >= top;
      const bool rightFits = rightGap >= 18 && geometry.shelfY - bookendHeight >= top;
      const auto overlapsPlant = [&](const Rect& rect) {
        const Plant& plant = result.plants[row];
        return plant.visible && rect.x < plant.rect.x + plant.rect.width &&
               rect.x + rect.width > plant.rect.x;
      };
      const bool chooseBoth = leftFits && rightFits && (seed & 0x03u) == 0u;
      const Rect leftBookend{centeredLeft - 12, geometry.shelfY - bookendHeight, 10, bookendHeight};
      const Rect rightBookend{centeredRight + 2, geometry.shelfY - bookendHeight, 10, bookendHeight};
      if (leftFits && !overlapsPlant(leftBookend) &&
          (chooseBoth || !rightFits || (seed & 1u) == 0u)) {
        result.bookends[row][0] = Bookend{true, leftBookend};
      }
      if (rightFits && !overlapsPlant(rightBookend) &&
          (chooseBoth || !leftFits || (seed & 1u) != 0u)) {
        result.bookends[row][1] = Bookend{true, rightBookend};
      }
    }
  }
}

}  // namespace

uint32_t stableHash(const Book& book, const size_t itemIndex) {
  uint32_t hash = 2166136261u;
  const char* key = book.key != nullptr ? book.key : "";
  for (const auto* p = reinterpret_cast<const unsigned char*>(key); *p != 0; ++p) {
    hash ^= *p;
    hash *= 16777619u;
  }
  hash ^= static_cast<uint32_t>(itemIndex + 1);
  hash *= 16777619u;
  hash ^= book.visualSeed;
  hash *= 16777619u;
  return hash;
}

PageEdgeGeometry pageEdgeGeometryFor(const Book& book, const Rect& spine) {
  PageEdgeGeometry geometry{};
  const bool bookish = isBookish(book);
  if (spine.width < THREE_ROW_BOOK_MIN_WIDTH || spine.height < (bookish ? 48 : 60)) return geometry;

  const int top = spine.y + 8;
  const int bottom = spine.y + spine.height - 9;
  const int innerHeight = bottom - top + 1;
  if (innerHeight <= 0) return geometry;

  const uint8_t notchCount = book.decorationStyle == 1 ? 1 : (book.decorationStyle == 2 || bookish ? 4 : 2);
  const int edgeWidth = bookish ? 8 : 5;
  const int edgeX = spine.x + spine.width - edgeWidth;
  geometry.pageBlock = {edgeX, top, edgeWidth, innerHeight};
  // The renderer clamps hatch spacing to five pixels; publish that same
  // bounded spacing here so planner data and painted geometry stay aligned.
  geometry.textureStep = static_cast<uint8_t>(bookish ? 5 : std::max(7, (innerHeight + 4) / 5));
  if (book.decorationStyle != 1) geometry.seam = {edgeX, top, 1, innerHeight};

  const uint32_t seed = stableHash(book, 43);
  if (bookish) {
    const uint8_t leanChoice = static_cast<uint8_t>((seed >> 17) % 5u);
    geometry.leanTopOffset = leanChoice == 0 ? -3 : (leanChoice == 1 ? 3 : 0);
  } else {
    const uint8_t leanChoice = static_cast<uint8_t>((seed >> 17) % 5u);
    geometry.leanTopOffset = leanChoice == 1 ? -2 : (leanChoice == 2 ? 2 : 0);
  }
  for (uint8_t index = 0; index < notchCount; ++index) {
    const int offset = innerHeight * (static_cast<int>(index) + 1) / (static_cast<int>(notchCount) + 1);
    const int jitter = static_cast<int>((seed >> (index * 3)) % 3u) - 1;
    const int y = std::clamp(top + offset + jitter, top, bottom);
    geometry.notches[index] = {spine.x + spine.width - 8, y, 4, 1};
  }
  geometry.notchCount = notchCount;
  return geometry;
}

SpineFinishGeometry spineFinishGeometryFor(const Book& book, const Rect& spine) {
  SpineFinishGeometry geometry{};
  if (!spineFinishHasIllustration(book) || spine.width < 40 || spine.height < 100) return geometry;
  // Cover art is a stable surface treatment, not a repeated thumbnail badge.
  // Most books get a broad cropped panel at a varied position; a small subset
  // gets full-spine art behind a narrow paper title strip.
  const uint32_t placement = stableHash(book, 73) % 16u;
  const uint32_t sizeVariant = stableHash(book, 79) % 3u;
  const int usableTop = spine.y + 3;
  const int usableBottom = spine.y + spine.height - 3;
  const int artWidth = spine.width - 4;
  const int regularArtHeight = std::clamp(spine.height * (20 + static_cast<int>(sizeVariant) * 4) / 100, 24, 46);
  if (placement == 0) {
    geometry.artworkPlacement = SpineFinishGeometry::ArtworkPlacement::FullSpine;
    geometry.picturePanel = {spine.x + 1, spine.y + 1, spine.width - 2, spine.height - 2};
    const int titleWidth = std::max(32, spine.width - 10);
    geometry.titleFace = {spine.x + (spine.width - titleWidth) / 2, spine.y + 5, titleWidth,
                          spine.height - 10};
    const int titleStripWidth = std::min(14, spine.width - 10);
    geometry.titleTreatment = {spine.x + (spine.width - titleStripWidth) / 2, spine.y + 5, titleStripWidth,
                               spine.height - 10};
    return geometry;
  }

  // Illustrated is a shelf finish, not a mandate to place art on every book.
  // Keep a stable text-only share so long titles retain their full spine and
  // the shelf reads as a varied physical collection.
  if (placement <= 3) return geometry;

  geometry.picturePanel.width = artWidth;
  geometry.picturePanel.height = regularArtHeight;
  geometry.picturePanel.x = spine.x + 2;
  const int titleInset = 5;
  const bool topPanel = placement >= 2 && placement <= 5;
  const bool middlePanel = placement >= 6 && placement <= 9;
  const bool bottomPanel = placement >= 10 && placement <= 13;
  if (topPanel || middlePanel || bottomPanel) {
    geometry.artworkPlacement = topPanel   ? SpineFinishGeometry::ArtworkPlacement::Top
                                : middlePanel ? SpineFinishGeometry::ArtworkPlacement::Middle
                                              : SpineFinishGeometry::ArtworkPlacement::Bottom;
    if (geometry.artworkPlacement == SpineFinishGeometry::ArtworkPlacement::Top) {
      geometry.picturePanel.y = usableTop;
      const int titleTop = geometry.picturePanel.y + regularArtHeight + titleInset;
      const int titleWidth = std::max(32, spine.width - 10);
      geometry.titleFace = {spine.x + (spine.width - titleWidth) / 2, titleTop, titleWidth,
                            usableBottom - titleTop};
    } else if (geometry.artworkPlacement == SpineFinishGeometry::ArtworkPlacement::Middle) {
      const int centeredY = spine.y + (spine.height - regularArtHeight) / 2;
      const int maxYWithReadableTitle = usableBottom - regularArtHeight - titleInset - 52;
      geometry.picturePanel.y = std::min(centeredY, maxYWithReadableTitle);
      const int titleTop = geometry.picturePanel.y + regularArtHeight + titleInset;
      const int titleWidth = std::max(32, spine.width - 10);
      geometry.titleFace = {spine.x + (spine.width - titleWidth) / 2, titleTop, titleWidth,
                            usableBottom - titleTop};
    } else {
      geometry.picturePanel.y = usableBottom - regularArtHeight;
      const int titleWidth = std::max(32, spine.width - 10);
      geometry.titleFace = {spine.x + (spine.width - titleWidth) / 2, usableTop, titleWidth,
                            geometry.picturePanel.y - titleInset - usableTop};
    }
  } else {
    geometry.artworkPlacement = SpineFinishGeometry::ArtworkPlacement::Large;
    const bool artOnly = placement == 15;
    geometry.omitTitle = artOnly;
    const int largePercent = artOnly ? 62 : 44 + static_cast<int>(sizeVariant) * 4;
    const int largeArtHeight = std::min(spine.height - 68, std::max(24, spine.height * largePercent / 100));
    geometry.picturePanel.height = std::max(24, largeArtHeight);
    geometry.picturePanel.y = usableTop;
    if (!artOnly) {
      const int titleTop = geometry.picturePanel.y + geometry.picturePanel.height + titleInset;
      const int titleWidth = std::max(32, spine.width - 10);
      geometry.titleFace = {spine.x + (spine.width - titleWidth) / 2, titleTop, titleWidth,
                            usableBottom - titleTop};
    }
  }
  geometry.titleFace.height = std::max(1, geometry.titleFace.height);
  return geometry;
}

BookishSpineGeometry bookishSpineGeometryFor(const Book& book, const Rect& spine) {
  BookishSpineGeometry geometry{};
  if (!isBookish(book) || spine.width < THREE_ROW_BOOK_MIN_WIDTH || spine.height < 48) return geometry;

  const uint32_t seed = stableHash(book, 47);
  const int paperHeight = std::clamp(spine.height / 24, 4, 11);
  geometry.paperTop = Rect{spine.x + 6, spine.y + 5, spine.width - 16, paperHeight};
  const int titleTop = geometry.paperTop.y + paperHeight + 8;
  int titleBottom = spine.y + spine.height - 18;
  const auto finishGeometry = spineFinishGeometryFor(book, spine);
  if (finishGeometry.hasPicturePanel()) {
    geometry.picturePanel = finishGeometry.picturePanel;
  }
  // Keep the type block clear of the exposed right-hand page leaves as well
  // as the left hinge. These are measured text bounds, not advance widths.
  if (finishGeometry.hasTitleFace()) {
    geometry.titleFace = finishGeometry.titleFace;
    geometry.titleFace.x = spine.x + 7;
    geometry.titleFace.width = spine.width - 16;
    const int faceBottom = geometry.titleFace.y + geometry.titleFace.height;
    if (geometry.titleFace.y < titleTop) {
      geometry.titleFace.y = titleTop;
      geometry.titleFace.height = std::max(1, faceBottom - titleTop);
    }
  } else {
    if (finishGeometry.hasPicturePanel()) titleBottom = geometry.picturePanel.y - 4;
    geometry.titleFace = Rect{spine.x + 7, titleTop, spine.width - 16,
                              std::max(1, titleBottom - titleTop + 1)};
  }

  const PageEdgeGeometry edge = pageEdgeGeometryFor(book, spine);
  geometry.pageEdge = edge.pageBlock;
  geometry.leanTopOffset = edge.leanTopOffset;
  geometry.paperSkew = static_cast<uint8_t>(1u + ((seed >> 5) & 1u));
  geometry.edgeSkew = static_cast<uint8_t>(1u + ((seed >> 9) & 1u));
  geometry.ornamentVariant = static_cast<uint8_t>((seed >> 13) % 3u);
  return geometry;
}

void includeRotatedGlyphInk(RotatedInkBounds& bounds, const int cursorX, const int cursorY,
                            const int fontAscender, const int glyphLeft, const int glyphTop,
                            const int glyphWidth, const int glyphHeight) {
  if (glyphWidth <= 0 || glyphHeight <= 0) return;
  const int x0 = cursorX + fontAscender - glyphTop;
  const int y0 = cursorY - glyphLeft - (glyphWidth - 1);
  const int x1 = x0 + glyphHeight - 1;
  const int y1 = cursorY - glyphLeft;
  if (!bounds.valid()) {
    bounds = RotatedInkBounds{x0, x1, y0, y1};
    return;
  }
  bounds.minX = std::min(bounds.minX, x0);
  bounds.maxX = std::max(bounds.maxX, x1);
  bounds.minY = std::min(bounds.minY, y0);
  bounds.maxY = std::max(bounds.maxY, y1);
}

int centeredRotatedBaselineX(const Rect& face, const RotatedInkBounds& ink, const int fallbackInkWidth) {
  if (face.width <= 0) return face.x + face.width / 2;
  if (!ink.valid()) {
    const int inkWidth = fallbackInkWidth > 0 ? std::min(fallbackInkWidth, face.width) : 0;
    return face.x + (face.width - inkWidth) / 2;
  }
  const int inkWidth = ink.maxX - ink.minX + 1;
  return face.x + (face.width - inkWidth) / 2 - ink.minX;
}

int centeredRotatedBaselineY(const Rect& face, const RotatedInkBounds& ink, const int fallbackTextAdvance) {
  if (face.height <= 0) return face.y + face.height / 2;
  if (!ink.valid()) return face.y + (face.height + std::max(0, fallbackTextAdvance)) / 2;
  const int inkHeight = ink.maxY - ink.minY + 1;
  return face.y + (face.height - inkHeight) / 2 - ink.minY;
}

int bookWidth(const Book& book, const Rect& bounds) {
  const int available = std::max(1, bounds.width - kShelfInset * 2);
  if (isCoverFace(book)) {
    const int coverWidth = std::max(MIN_BOOK_WIDTH, bookHeight(book, bounds) * 2 / 3);
    return std::min(coverWidth, available);
  }
  const bool bookish = isBookish(book);
  const int minimumWidth = bookish ? MIN_BOOK_WIDTH - 4 : MIN_BOOK_WIDTH;
  const int maximumWidth = bookish ? MAX_BOOK_WIDTH + 8 : MAX_BOOK_WIDTH;
  const int width = minimumWidth +
                    static_cast<int>(stableHash(book, 1) % static_cast<uint32_t>(maximumWidth - minimumWidth + 1));
  if (available <= minimumWidth) return available;
  return std::min(width, available);
}

int bookHeight(const Book& book, const Rect& bounds) {
  const int available = std::max(12, bounds.height - SHELF_BOTTOM_GAP);
  if (available <= MIN_BOOK_HEIGHT) return available;

  // Use the actual book region rather than a fixed pixel height. Most books
  // sit around 82% of the available height, with a bounded spread and a hard
  // 74-90% envelope so the row stays book-like instead of becoming a chart.
  const bool bookish = isBookish(book);
  const int lower = std::max(MIN_BOOK_HEIGHT, available * (bookish ? 68 : 74) / 100);
  const int upper = std::min(MAX_BOOK_HEIGHT, available * (bookish ? 94 : 90) / 100);
  if (upper <= lower) return available;
  const int targetHeight = available * (bookish ? 81 : 82) / 100;
  const int variation = std::max(bookish ? 8 : 6, available * (bookish ? 12 : 7) / 100);
  const int offset = static_cast<int>((stableHash(book, 7) >> 8) % (variation * 2 + 1)) - variation;
  return std::clamp(targetHeight + offset, lower, upper);
}

SpineStyle styleFor(const Book& book) {
  const uint32_t hash = stableHash(book, 3);
  const uint32_t roll = hash & 7u;
  if (book.decorationStyle == 1) {
    if (roll < 5u) return SpineStyle::Plain;
    return static_cast<SpineStyle>(1u + ((hash >> 3) % 3u));
  }
  if (book.decorationStyle == 2) {
    if (roll == 0u) return SpineStyle::Plain;
    uint8_t style = static_cast<uint8_t>(1u + ((hash >> 3) % 8u));
    if (book.compact && style > static_cast<uint8_t>(SpineStyle::InsetDivider)) {
      style = static_cast<uint8_t>(1u + ((style - 1u) % 3u));
    }
    return static_cast<SpineStyle>(style);
  }
  if (isBookish(book)) {
    uint8_t style = static_cast<uint8_t>(1u + ((hash >> 3) % 8u));
    if (book.compact && style > static_cast<uint8_t>(SpineStyle::InsetDivider)) {
      style = static_cast<uint8_t>(1u + ((style - 1u) % 3u));
    }
    return static_cast<SpineStyle>(style);
  }
  if (roll < 3u) return SpineStyle::Plain;
  uint8_t style = static_cast<uint8_t>(1u + ((hash >> 3) % 8u));
  if (book.compact && style > static_cast<uint8_t>(SpineStyle::InsetDivider)) {
    style = static_cast<uint8_t>(1u + ((style - 1u) % 3u));
  }
  return static_cast<SpineStyle>(style);
}

SpineTone toneFor(const Book& book) {
  if (isBookish(book)) {
    switch (stableHash(book, 11) % 8u) {
      case 0: return SpineTone::DarkGray;
      case 1:
      case 2:
      case 3: return SpineTone::LightGray;
      default: return SpineTone::White;
    }
  }
  switch (stableHash(book, 11) % 8u) {
    case 4:
    case 5:
      return SpineTone::LightGray;
    case 6:
    case 7:
      return SpineTone::DarkGray;
    default:
      return SpineTone::White;
  }
}

SpineFinish spineFinishFor(const Book& book) {
  return book.spineFinish <= static_cast<uint8_t>(SpineFinish::Illustrated) ? static_cast<SpineFinish>(book.spineFinish)
                                                                            : SpineFinish::Classic;
}

uint8_t spineFinishShadeFor(const Book& book) { return static_cast<uint8_t>(stableHash(book, 53) & 1u); }

uint8_t spineFinishBodyShadeFor(const Book& book) {
  const uint32_t seed = stableHash(book, 57);
  if (seed % 3u == 0u) return 0;  // Leave some books clean for a natural mixed shelf.
  return static_cast<uint8_t>(1u + ((seed >> 3) & 1u));
}

bool spineFinishHasIllustration(const Book& book) {
  return spineFinishFor(book) == SpineFinish::Illustrated && (stableHash(book, 59) % 3u) == 0u;
}

bool isBookish(const Book& book) {
  return book.decorationStyle == static_cast<uint8_t>(DecorationStyle::Bookish);
}

Rect shelfRect(const Page& page, const Rect& bounds) {
  const int shelfY = bounds.y + std::max(1, bounds.height - SHELF_BOTTOM_GAP);
  if (page.itemCount == 0) {
    return Rect{bounds.x, shelfY, std::max(1, bounds.width), SHELF_PLANK_HEIGHT};
  }

  int occupiedLeft = page.slots[0].rect.x;
  int occupiedRight = page.slots[0].rect.x + page.slots[0].rect.width;
  for (size_t slot = 1; slot < page.itemCount; ++slot) {
    occupiedLeft = std::min(occupiedLeft, page.slots[slot].rect.x);
    occupiedRight = std::max(occupiedRight, page.slots[slot].rect.x + page.slots[slot].rect.width);
  }
  if (page.plant.visible) {
    occupiedLeft = std::min(occupiedLeft, page.plant.rect.x);
    occupiedRight = std::max(occupiedRight, page.plant.rect.x + page.plant.rect.width);
  }
  for (const auto& bookend : page.bookends) {
    if (!bookend.visible) continue;
    occupiedLeft = std::min(occupiedLeft, bookend.rect.x);
    occupiedRight = std::max(occupiedRight, bookend.rect.x + bookend.rect.width);
  }

  const int overhang = std::clamp(bounds.width / 40, SHELF_OVERHANG_MIN, SHELF_OVERHANG_MAX);
  const int left = std::max(bounds.x, occupiedLeft - overhang);
  const int right = std::min(bounds.x + bounds.width, occupiedRight + overhang);
  return Rect{left, shelfY, std::max(1, right - left), SHELF_PLANK_HEIGHT};
}

Rect twoRowShelfRect(const TwoRowPage& page, const Rect& bounds, const size_t row) {
  const auto geometry = twoRowGeometry(bounds, std::min<size_t>(row, 1));
  bool found = false;
  for (size_t index = 0; index < page.itemCount; ++index) {
    const auto& slot = page.slots[index];
    if (slot.rect.y < geometry.bookTop || slot.rect.y >= geometry.shelfY) continue;
    found = true;
  }
  if (!found) return Rect{bounds.x, geometry.shelfY, 0, 0};
  // Each populated row owns the full intended shelf width, like the original
  // Spine. An empty row has no shelf at all, preventing a detached plank on a
  // partial final page.
  return Rect{bounds.x, geometry.shelfY, std::max(1, bounds.width), TWO_ROW_SHELF_HEIGHT};
}

Page pageForSelection(const Book* books, const size_t bookCount, size_t selectedIndex, const Rect& bounds) {
  Page result{};
  if (books == nullptr || bookCount == 0) return result;
  const size_t count = std::min(bookCount, MAX_BOOKS);
  selectedIndex = std::min(selectedIndex, count - 1);

  size_t start = 0;
  uint8_t pageNumber = 1;
  while (start < count && pageNumber <= MAX_BOOKS) {
    const Page candidate = pageAtStart(books, count, start, bounds);
    if (candidate.itemCount == 0) break;
    if (selectedIndex >= candidate.firstIndex && selectedIndex < candidate.firstIndex + candidate.itemCount) {
      result = candidate;
      result.pageNumber = pageNumber;
      break;
    }
    start += candidate.itemCount;
    ++pageNumber;
  }
  result.pageCount = static_cast<uint8_t>(pageCountFor(books, count, bounds));
  return result;
}

size_t nextPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex, const Rect& bounds) {
  const Page current = pageForSelection(books, bookCount, selectedIndex, bounds);
  if (current.itemCount == 0 || current.pageCount <= 1 || current.pageNumber >= current.pageCount) return 0;
  return current.firstIndex + current.itemCount;
}

size_t previousPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex, const Rect& bounds) {
  const Page current = pageForSelection(books, bookCount, selectedIndex, bounds);
  if (current.itemCount == 0 || current.pageCount <= 1) return 0;
  if (current.firstIndex == 0) {
    size_t start = 0;
    size_t last = 0;
    while (start < std::min(bookCount, MAX_BOOKS)) {
      const Page candidate = pageAtStart(books, std::min(bookCount, MAX_BOOKS), start, bounds);
      if (candidate.itemCount == 0) break;
      last = start;
      start += candidate.itemCount;
    }
    return last;
  }

  size_t start = 0;
  size_t previous = 0;
  while (start < current.firstIndex) {
    const Page candidate = pageAtStart(books, std::min(bookCount, MAX_BOOKS), start, bounds);
    if (candidate.itemCount == 0) break;
    previous = start;
    start += candidate.itemCount;
  }
  return previous;
}

TwoRowPage twoRowPageForSelection(const Book* books, const size_t bookCount, size_t selectedIndex,
                                  const Rect& bounds) {
  TwoRowPage result{};
  const size_t count = bookCount;
  if (books == nullptr || count == 0) return result;
  selectedIndex = std::min(selectedIndex, count - 1);

  size_t start = 0;
  size_t pageNumber = 1;
  while (start < count && pageNumber <= 255) {
    const TwoRowPage candidate = twoRowPageAtStart(books, count, start, bounds);
    if (candidate.itemCount == 0) break;
    if (selectedIndex >= candidate.firstIndex && selectedIndex < candidate.firstIndex + candidate.itemCount) {
      result = candidate;
      result.pageNumber = static_cast<uint8_t>(std::min<size_t>(pageNumber, 255));
      break;
    }
    start += candidate.itemCount;
    ++pageNumber;
  }
  result.pageCount = static_cast<uint8_t>(std::min<size_t>(255, twoRowPageCountFor(books, count, bounds)));
  return result;
}

size_t twoRowNextPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex,
                           const Rect& bounds) {
  const TwoRowPage current = twoRowPageForSelection(books, bookCount, selectedIndex, bounds);
  if (current.itemCount == 0 || current.pageCount <= 1 || current.pageNumber >= current.pageCount) return 0;
  return current.firstIndex + current.itemCount;
}

size_t twoRowPreviousPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex,
                               const Rect& bounds) {
  const TwoRowPage current = twoRowPageForSelection(books, bookCount, selectedIndex, bounds);
  if (current.itemCount == 0 || current.pageCount <= 1) return 0;
  if (current.firstIndex == 0) {
    size_t start = 0;
    size_t last = 0;
    while (start < bookCount) {
      const TwoRowPage page = twoRowPageAtStart(books, bookCount, start, bounds);
      if (page.itemCount == 0) break;
      last = start;
      start += page.itemCount;
    }
    return last;
  }

  size_t start = 0;
  size_t previous = 0;
  while (start < current.firstIndex) {
    const TwoRowPage page = twoRowPageAtStart(books, bookCount, start, bounds);
    if (page.itemCount == 0) break;
    previous = start;
    start += page.itemCount;
  }
  return previous;
}

void threeRowPageForSelection(const Book* books, const size_t bookCount, size_t selectedIndex,
                              const Rect& bounds, ThreeRowPage& result) {
  result = {};
  if (books == nullptr || bookCount == 0) return;
  selectedIndex = std::min(selectedIndex, bookCount - 1);

  size_t start = 0;
  size_t pages = 0;
  size_t selectedPageStart = 0;
  uint8_t selectedPageNumber = 0;
  uint8_t selectedItemCount = 0;
  while (start < bookCount && pages < 255) {
    threeRowPageAtStartInto(books, bookCount, start, bounds, result);
    if (result.itemCount == 0) {
      result = {};
      break;
    }
    if (selectedPageNumber == 0 && selectedIndex >= result.firstIndex &&
        selectedIndex < result.firstIndex + result.itemCount) {
      selectedPageStart = result.firstIndex;
      selectedPageNumber = static_cast<uint8_t>(pages + 1);
      selectedItemCount = result.itemCount;
    }
    start += result.itemCount;
    ++pages;
  }

  if (selectedPageNumber != 0) {
    threeRowPageAtStartInto(books, bookCount, selectedPageStart, bounds, result);
    if (result.itemCount != selectedItemCount) {
      result = {};
    } else {
      result.pageNumber = selectedPageNumber;
    }
  } else {
    result = {};
  }
  result.pageCount = static_cast<uint8_t>(std::min<size_t>(255, pages));
}

ThreeRowPage threeRowPageForSelection(const Book* books, const size_t bookCount, const size_t selectedIndex,
                                      const Rect& bounds) {
  ThreeRowPage result{};
  threeRowPageForSelection(books, bookCount, selectedIndex, bounds, result);
  return result;
}

size_t threeRowNextPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex,
                             const Rect& bounds) {
  ThreeRowPage current{};
  threeRowPageForSelection(books, bookCount, selectedIndex, bounds, current);
  if (current.itemCount == 0 || current.pageCount <= 1 || current.pageNumber >= current.pageCount) return 0;
  return current.firstIndex + current.itemCount;
}

size_t threeRowPreviousPageStart(const Book* books, const size_t bookCount, const size_t selectedIndex,
                                 const Rect& bounds) {
  ThreeRowPage current{};
  threeRowPageForSelection(books, bookCount, selectedIndex, bounds, current);
  if (current.itemCount == 0 || current.pageCount <= 1) return 0;
  if (current.firstIndex == 0) {
    size_t start = 0;
    size_t last = 0;
    ThreeRowPage page{};
    while (start < bookCount) {
      threeRowPageAtStartInto(books, bookCount, start, bounds, page);
      if (page.itemCount == 0) break;
      last = start;
      start += page.itemCount;
    }
    return last;
  }
  size_t start = 0;
  size_t previous = 0;
  ThreeRowPage page{};
  while (start < current.firstIndex) {
    threeRowPageAtStartInto(books, bookCount, start, bounds, page);
    if (page.itemCount == 0) break;
    previous = start;
    start += page.itemCount;
  }
  return previous;
}

Rect threeRowShelfRect(const ThreeRowPage& page, const Rect& bounds, const size_t row) {
  const auto geometry = threeRowGeometry(bounds, std::min<size_t>(row, 2));
  for (size_t index = 0; index < page.itemCount; ++index) {
    const auto& slot = page.slots[index];
    if (slot.rect.y >= geometry.top && slot.rect.y < geometry.shelfY) {
      return Rect{bounds.x, geometry.shelfY, std::max(1, bounds.width), THREE_ROW_SHELF_HEIGHT};
    }
  }
  return Rect{bounds.x, geometry.shelfY, 0, 0};
}

bool makeSpineText(char* output, const size_t outputCapacity, const char* text, const Rect& spine,
                   const int minimumWidth, const int minimumHeight, const int codepointDivisor,
                   const size_t minimumCodepoints, const size_t maximumCodepoints) {
  if (output == nullptr || outputCapacity == 0) return false;
  output[0] = '\0';
  if (text == nullptr || *text == '\0' || spine.width < minimumWidth || spine.height < minimumHeight) return false;

  const size_t maxCodepoints = static_cast<size_t>(
      std::clamp((spine.height - 12) / codepointDivisor, static_cast<int>(minimumCodepoints),
                 static_cast<int>(maximumCodepoints)));
  size_t inputOffset = 0;
  size_t outputOffset = 0;
  size_t codepoints = 0;
  bool truncated = false;
  while (text[inputOffset] != '\0') {
    const auto* bytes = reinterpret_cast<const unsigned char*>(text + inputOffset);
    const size_t length = sequenceLength(*bytes);
    if (!validSequence(text + inputOffset, length)) return false;
    // Never intentionally draw the Unicode replacement glyph on a binding.
    // The renderer's font coverage check separately rejects codepoints that
    // would fall back to a replacement glyph.
    if (length == 3 && bytes[0] == 0xEFu && bytes[1] == 0xBFu && bytes[2] == 0xBDu) return false;
    if (codepoints >= maxCodepoints || outputOffset + length + 1 >= outputCapacity) {
      truncated = true;
      break;
    }
    std::memcpy(output + outputOffset, text + inputOffset, length);
    outputOffset += length;
    inputOffset += length;
    ++codepoints;
  }
  if (codepoints == 0) return false;

  if (truncated) {
    if (outputOffset + 3 >= outputCapacity) return false;
    output[outputOffset++] = '.';
    output[outputOffset++] = '.';
    output[outputOffset++] = '.';
  }
  output[outputOffset] = '\0';
  return true;
}

bool makeTitle(char* output, const size_t outputCapacity, const char* title, const Rect& spine) {
  // Budget by usable vertical pixels, then let measured font advances decide
  // the final fit. A fixed eleven-character cap wastes long spines.
  return makeSpineText(output, outputCapacity, title, spine, 32, 52, 8, 4, 32);
}

bool makeBookTitle(char* output, const size_t outputCapacity, const Book& book, const Rect& spine) {
  const auto makeBookishTitle = [&](const char* text) {
    if (outputCapacity < 8) return false;
    const size_t maximumCodepoints = std::min<size_t>(39, outputCapacity - 4);
    // Bookish geometry intentionally narrows its title face around the hinge
    // and page edge. Font-ink fitting downstream decides whether the glyphs
    // actually fit; the whole spine need not be 32 pixels wide.
    return makeSpineText(output, outputCapacity, text, spine, 24, 48, 4, 4, maximumCodepoints);
  };
  // A valid metadata title always wins.  A filename stem is only a fallback
  // for absent or malformed metadata; a valid title that does not fit or is
  // not covered by the selected display font is intentionally omitted rather
  // than silently replaced.
  if (book.title != nullptr && *book.title != '\0') {
    if (validUtf8Text(book.title)) {
      return isBookish(book) ? makeBookishTitle(book.title) : makeTitle(output, outputCapacity, book.title, spine);
    }
  }

  char fallback[64];
  if (!copyFilenameStem(fallback, sizeof(fallback), book.key)) return false;
  return isBookish(book) ? makeBookishTitle(fallback) : makeTitle(output, outputCapacity, fallback, spine);
}

bool makeAuthor(char* output, const size_t outputCapacity, const char* author, const Rect& spine) {
  return makeSpineText(output, outputCapacity, author, spine, 36, 60, 12, 3, 5);
}

}  // namespace SpineShelfPlanner
