#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "src/util/HomeSnapshotPolicy.h"
#include "src/util/SpineFinishPalette.h"
#include "src/util/SpineShelfPlanner.h"

namespace {

using SpineShelfPlanner::Book;
using SpineShelfPlanner::Page;
using SpineShelfPlanner::Rect;

constexpr Rect kWideShelf{6, 220, 788, 160};

std::array<Book, 10> books() {
  return {{{"book-0", "A short title", 0},
           {"book-1", "A much longer title that will be abbreviated", 23},
           {"book-2", "UTF-8 — café", 50},
           {"book-3", "Fourth", 100},
           {"book-4", "Fifth", 17},
           {"book-5", "Sixth", 42},
           {"book-6", "Seventh", 61},
           {"book-7", "Eighth", 77},
           {"book-8", "Ninth", 88},
           {"book-9", "Tenth", 99}}};
}

}  // namespace

namespace {

template <size_t Count>
void captureThreeRowSnapshot(const std::array<Book, Count>& books,
                             const SpineShelfPlanner::ThreeRowPage& page,
                             std::array<uint64_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY>& pathKeys,
                             std::array<HomeSnapshotPolicy::SnapshotRect,
                                        SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY>& rects) {
  pathKeys.fill(0);
  rects.fill({});
  for (size_t slot = 0; slot < page.itemCount; ++slot) {
    const auto& planned = page.slots[slot];
    const size_t localIndex = planned.itemIndex - page.firstIndex;
    pathKeys[localIndex] = books[planned.itemIndex].visualSeed + 1;
    rects[localIndex] = {static_cast<int16_t>(planned.rect.x), static_cast<int16_t>(planned.rect.y),
                         static_cast<int16_t>(planned.rect.width), static_cast<int16_t>(planned.rect.height)};
  }
}

}  // namespace

TEST(SpineShelfPlanner, TwentyTwoVariedWidthBooksRepackAfterBookFifteenMovesToRecentFront) {
  constexpr size_t bookCount = 22;
  std::array<std::array<char, 16>, bookCount> keys{};
  std::array<Book, bookCount> booksInRecentOrder{};
  for (size_t index = 0; index < bookCount; ++index) {
    std::snprintf(keys[index].data(), keys[index].size(), "varied-%02u", static_cast<unsigned>(index));
    booksInRecentOrder[index].key = keys[index].data();
    booksInRecentOrder[index].title = "Mixed width";
    booksInRecentOrder[index].visualSeed = static_cast<uint32_t>(index * 17 + 3);
  }

  constexpr Rect bounds{6, 220, 788, 160};
  const auto beforeMove = SpineShelfPlanner::threeRowPageForSelection(
      booksInRecentOrder.data(), bookCount, 15, bounds);
  ASSERT_EQ(beforeMove.firstIndex, 0u);
  ASSERT_EQ(beforeMove.itemCount, bookCount);
  std::array<uint64_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> savedPaths{};
  std::array<uint64_t, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> currentPaths{};
  std::array<HomeSnapshotPolicy::SnapshotRect, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> savedRects{};
  std::array<HomeSnapshotPolicy::SnapshotRect, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY> currentRects{};
  captureThreeRowSnapshot(booksInRecentOrder, beforeMove, savedPaths, savedRects);

  const Book selected = booksInRecentOrder[15];
  for (size_t index = 15; index > 0; --index) booksInRecentOrder[index] = booksInRecentOrder[index - 1];
  booksInRecentOrder[0] = selected;
  const auto afterMove = SpineShelfPlanner::threeRowPageForSelection(
      booksInRecentOrder.data(), bookCount, 0, bounds);
  ASSERT_EQ(afterMove.firstIndex, 0u);
  ASSERT_EQ(afterMove.itemCount, bookCount);
  captureThreeRowSnapshot(booksInRecentOrder, afterMove, currentPaths, currentRects);

  EXPECT_FALSE(HomeSnapshotPolicy::threeRowPageStructureMatches(
      true, beforeMove.firstIndex == afterMove.firstIndex, beforeMove.itemCount, afterMove.itemCount,
      savedPaths, currentPaths, savedRects, currentRects));
  bool rowCenteringChanged = false;
  for (size_t slot = 0; slot < bookCount; ++slot) {
    rowCenteringChanged = rowCenteringChanged || savedRects[slot].x != currentRects[slot].x;
  }
  EXPECT_TRUE(rowCenteringChanged);

  // A rebuilt snapshot can be reused on subsequent reopen/return cycles while
  // the selected book remains first and the row geometry is unchanged.
  const auto rebuiltPaths = currentPaths;
  const auto rebuiltRects = currentRects;
  for (int cycle = 0; cycle < 2; ++cycle) {
    const auto reopened = SpineShelfPlanner::threeRowPageForSelection(
        booksInRecentOrder.data(), bookCount, 0, bounds);
    captureThreeRowSnapshot(booksInRecentOrder, reopened, currentPaths, currentRects);
    EXPECT_TRUE(HomeSnapshotPolicy::threeRowPageStructureMatches(
        true, afterMove.firstIndex == reopened.firstIndex, afterMove.itemCount, reopened.itemCount,
        rebuiltPaths, currentPaths, rebuiltRects, currentRects));
  }
}

TEST(SpineShelfPlanner, DimensionsAreDeterministicAndBottomAligned) {
  const auto input = books();
  const Page first = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, kWideShelf);
  const Page second = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, kWideShelf);
  ASSERT_EQ(first.itemCount, second.itemCount);
  ASSERT_GT(first.itemCount, 0);
  for (size_t i = 0; i < first.itemCount; ++i) {
    EXPECT_EQ(first.slots[i].itemIndex, second.slots[i].itemIndex);
    EXPECT_EQ(first.slots[i].rect.x, second.slots[i].rect.x);
    EXPECT_EQ(first.slots[i].rect.y, second.slots[i].rect.y);
    EXPECT_EQ(first.slots[i].rect.width, second.slots[i].rect.width);
    EXPECT_EQ(first.slots[i].rect.height, second.slots[i].rect.height);
    EXPECT_EQ(first.slots[i].rect.y + first.slots[i].rect.height,
              kWideShelf.y + kWideShelf.height - SpineShelfPlanner::SHELF_BOTTOM_GAP);
    EXPECT_GE(first.slots[i].rect.width, SpineShelfPlanner::MIN_BOOK_WIDTH);
    EXPECT_LE(first.slots[i].rect.width, SpineShelfPlanner::MAX_BOOK_WIDTH);
    EXPECT_GE(first.slots[i].rect.height, SpineShelfPlanner::MIN_BOOK_HEIGHT);
    EXPECT_LE(first.slots[i].rect.height, SpineShelfPlanner::MAX_BOOK_HEIGHT);
    EXPECT_GT(first.slots[i].rect.width, 0);
    EXPECT_GT(first.slots[i].rect.height, 0);
  }
}

TEST(SpineShelfPlanner, FocusFrameBoundsIncludeTheCompleteRightBorder) {
  const Rect finalSlot{74, 138, 46, 174};
  const auto frame = SpineShelfPlanner::focusFrameFor(finalSlot);

  ASSERT_TRUE(frame.valid());
  EXPECT_EQ(frame.left, finalSlot.x - 1);
  EXPECT_EQ(frame.right, finalSlot.x + finalSlot.width);
  EXPECT_EQ(frame.top, finalSlot.y - 1);
  EXPECT_EQ(frame.bottom, finalSlot.y + finalSlot.height - 1);
  EXPECT_TRUE(frame.updateBounds.contains(frame.left, frame.top));
  EXPECT_TRUE(frame.updateBounds.contains(frame.right, frame.top));
  EXPECT_TRUE(frame.updateBounds.contains(frame.left, frame.bottom));
  EXPECT_TRUE(frame.updateBounds.contains(frame.right, frame.bottom));
  EXPECT_EQ(frame.updateBounds.width, finalSlot.width + 2);
  EXPECT_EQ(frame.updateBounds.height, finalSlot.height + 1);

  // Computing a focus region must not change the final geometry shared by
  // rendering and hit testing.
  EXPECT_EQ(finalSlot.x, 74);
  EXPECT_EQ(finalSlot.y, 138);
  EXPECT_EQ(finalSlot.width, 46);
  EXPECT_EQ(finalSlot.height, 174);
}

TEST(SpineShelfPlanner, FocusFrameRejectsSlotsTooSmallForTheThreeSidedStroke) {
  EXPECT_FALSE(SpineShelfPlanner::focusFrameFor(Rect{10, 10, 2, 20}).valid());
  EXPECT_FALSE(SpineShelfPlanner::focusFrameFor(Rect{10, 10, 20, 2}).valid());
}

TEST(SpineShelfPlanner, DeselectionRestoresExactPreviouslyRenderedAdjacentSlotGeometry) {
  SpineShelfPlanner::RenderedFocusGeometry renderedFocus;
  const Rect previousSlot{38, 144, 42, 170};
  const Rect adjacentSlot{84, 136, 48, 178};
  renderedFocus.remember(3, previousSlot);

  // The planner's current candidate is the adjacent selection, but deselection
  // must restore the geometry of the item whose focus was actually painted.
  const auto deselection = SpineShelfPlanner::focusGeometryForDeselection(renderedFocus, 3, adjacentSlot);
  ASSERT_TRUE(deselection.restoredPreviousGeometry);
  const auto& erasedSlot = deselection.finalSlot;
  const auto& erasedFrame = deselection.frame;
  EXPECT_EQ(erasedSlot.x, previousSlot.x);
  EXPECT_EQ(erasedSlot.y, previousSlot.y);
  EXPECT_EQ(erasedSlot.width, previousSlot.width);
  EXPECT_EQ(erasedSlot.height, previousSlot.height);
  EXPECT_EQ(SpineShelfPlanner::slotRightEdgeX(erasedSlot), previousSlot.x + previousSlot.width - 1);
  EXPECT_EQ(erasedFrame.left, previousSlot.x - 1);
  EXPECT_EQ(erasedFrame.right, previousSlot.x + previousSlot.width);
  EXPECT_EQ(erasedFrame.top, previousSlot.y - 1);
  EXPECT_EQ(erasedFrame.bottom, previousSlot.y + previousSlot.height - 1);
  EXPECT_NE(erasedFrame.right, adjacentSlot.x + adjacentSlot.width);

  renderedFocus.remember(4, adjacentSlot);
  const auto nextDeselect = SpineShelfPlanner::focusGeometryForDeselection(renderedFocus, 4, previousSlot);
  ASSERT_TRUE(nextDeselect.restoredPreviousGeometry);
  const auto& nextSlot = nextDeselect.finalSlot;
  const auto& nextFrame = nextDeselect.frame;
  EXPECT_EQ(nextSlot.x, adjacentSlot.x);
  EXPECT_EQ(nextSlot.y, adjacentSlot.y);
  EXPECT_EQ(nextFrame.left, adjacentSlot.x - 1);
  EXPECT_EQ(nextFrame.right, adjacentSlot.x + adjacentSlot.width);
}

TEST(SpineShelfPlanner, NewlyRenderedPageReplacesPreviousPageFocusGeometry) {
  SpineShelfPlanner::RenderedFocusGeometry renderedFocus;
  renderedFocus.remember(8, Rect{20, 150, 40, 160});

  // A page repaint removes the previous frame; recording its selected item
  // then gives later deselection the geometry actually rendered on that page.
  renderedFocus.clear();
  const Rect newPageSlot{612, 142, 52, 168};
  renderedFocus.remember(9, newPageSlot);

  const auto wrongItem = SpineShelfPlanner::focusGeometryForDeselection(renderedFocus, 8, Rect{600, 140, 40, 170});
  EXPECT_FALSE(wrongItem.restoredPreviousGeometry);
  EXPECT_EQ(wrongItem.finalSlot.x, 600);

  // The wrong-item lookup leaves the saved new-page selection intact.
  const auto deselection = SpineShelfPlanner::focusGeometryForDeselection(renderedFocus, 9, Rect{0, 0, 1, 1});
  ASSERT_TRUE(deselection.restoredPreviousGeometry);
  const auto& erasedSlot = deselection.finalSlot;
  const auto& erasedFrame = deselection.frame;
  EXPECT_EQ(erasedSlot.x, newPageSlot.x);
  EXPECT_EQ(erasedSlot.width, newPageSlot.width);
  EXPECT_EQ(erasedFrame.left, newPageSlot.x - 1);
  EXPECT_EQ(erasedFrame.right, newPageSlot.x + newPageSlot.width);
}

TEST(SpineShelfPlanner, TallerAvailableRegionProducesBookLikeProportions) {
  const auto input = books();
  const Rect bounds{0, 0, 480, 280};
  const Page page = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(page.itemCount, 0);
  int tallest = 0;
  const int usableHeight = bounds.height - SpineShelfPlanner::SHELF_BOTTOM_GAP;
  for (size_t i = 0; i < page.itemCount; ++i) {
    tallest = std::max(tallest, page.slots[i].rect.height);
    EXPECT_GE(page.slots[i].rect.height, usableHeight * 74 / 100);
    EXPECT_LE(page.slots[i].rect.height, usableHeight * 90 / 100);
  }
  EXPECT_GE(tallest, usableHeight * 80 / 100);
}

TEST(SpineShelfPlanner, CentersPartialAndFullShelfCompositions) {
  const auto input = books();
  for (const Rect bounds : {Rect{0, 0, 300, 280}, Rect{0, 0, 620, 280}}) {
    const Page page = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
    ASSERT_GT(page.itemCount, 0);
    int left = page.slots[0].rect.x;
    int right = page.slots[page.itemCount - 1].rect.x + page.slots[page.itemCount - 1].rect.width;
    if (page.plant.visible) {
      left = std::min(left, page.plant.rect.x);
      right = std::max(right, page.plant.rect.x + page.plant.rect.width);
    }
    EXPECT_LE(std::abs((left + right) - (bounds.x * 2 + bounds.width)), 2);
    EXPECT_GE(left, bounds.x);
    EXPECT_LE(right, bounds.x + bounds.width);
  }
}

TEST(SpineShelfPlanner, ShelfIsCenteredAndHasBoundedBookOverhang) {
  const auto input = books();
  const Rect bounds{6, 220, 788, 160};
  const Page page = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(page.itemCount, 0);
  const Rect shelf = SpineShelfPlanner::shelfRect(page, bounds);
  int occupiedLeft = page.slots[0].rect.x;
  int occupiedRight = page.slots[page.itemCount - 1].rect.x + page.slots[page.itemCount - 1].rect.width;
  if (page.plant.visible) {
    occupiedLeft = std::min(occupiedLeft, page.plant.rect.x);
    occupiedRight = std::max(occupiedRight, page.plant.rect.x + page.plant.rect.width);
  }
  EXPECT_EQ(shelf.y, bounds.y + bounds.height - SpineShelfPlanner::SHELF_BOTTOM_GAP);
  EXPECT_EQ(shelf.height, SpineShelfPlanner::SHELF_PLANK_HEIGHT);
  EXPECT_GE(shelf.height, 20);
  EXPECT_GE(occupiedLeft - shelf.x, SpineShelfPlanner::SHELF_OVERHANG_MIN);
  EXPECT_GE(shelf.x + shelf.width - occupiedRight, SpineShelfPlanner::SHELF_OVERHANG_MIN);
  EXPECT_LE(occupiedLeft - shelf.x, SpineShelfPlanner::SHELF_OVERHANG_MAX);
  EXPECT_LE(shelf.x + shelf.width - occupiedRight, SpineShelfPlanner::SHELF_OVERHANG_MAX);
  EXPECT_LE(std::abs((shelf.x * 2 + shelf.width) - (bounds.x * 2 + bounds.width)), 2);
  EXPECT_GE(shelf.x, bounds.x);
  EXPECT_LE(shelf.x + shelf.width, bounds.x + bounds.width);
}

TEST(SpineShelfPlanner, PacksLeftToRightAndPaginatesAtBoundaries) {
  const auto input = books();
  const Page first = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, Rect{0, 0, 180, 120});
  ASSERT_GT(first.itemCount, 0);
  EXPECT_EQ(first.pageNumber, 1);
  EXPECT_GT(first.pageCount, 1);
  for (size_t i = 1; i < first.itemCount; ++i) {
    EXPECT_GT(first.slots[i].rect.x, first.slots[i - 1].rect.x);
    EXPECT_LE(first.slots[i - 1].rect.x + first.slots[i - 1].rect.width + SpineShelfPlanner::BOOK_GAP,
              first.slots[i].rect.x);
  }
  const size_t next = SpineShelfPlanner::nextPageStart(input.data(), input.size(), 0, Rect{0, 0, 180, 120});
  ASSERT_GT(next, first.firstIndex);
  const Page nextPage = SpineShelfPlanner::pageForSelection(input.data(), input.size(), next, Rect{0, 0, 180, 120});
  EXPECT_EQ(nextPage.firstIndex, next);
  EXPECT_EQ(nextPage.pageNumber, 2);
  EXPECT_EQ(SpineShelfPlanner::previousPageStart(input.data(), input.size(), next, Rect{0, 0, 180, 120}), 0u);
}

TEST(SpineShelfPlanner, HitRectanglesMatchPlannerAndSelectionPages) {
  const auto input = books();
  const Page page = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 3, kWideShelf);
  ASSERT_GT(page.itemCount, 0);
  for (size_t i = 0; i < page.itemCount; ++i) {
    const auto& rect = page.slots[i].rect;
    EXPECT_TRUE(rect.contains(rect.x, rect.y));
    EXPECT_TRUE(rect.contains(rect.x + rect.width - 1, rect.y + rect.height - 1));
    EXPECT_FALSE(rect.contains(rect.x + rect.width, rect.y));
  }
  EXPECT_EQ(page.firstIndex, SpineShelfPlanner::pageForSelection(input.data(), input.size(), page.firstIndex, kWideShelf).firstIndex);
}

TEST(SpineShelfPlanner, TitlesAreUtf8SafeAndGracefullyOmittedWhenNarrow) {
  char output[40]{};
  const auto input = books();
  EXPECT_TRUE(SpineShelfPlanner::makeTitle(output, sizeof(output), input[2].title, Rect{0, 0, 40, 140}));
  EXPECT_NE(std::strstr(output, "caf"), nullptr);
  EXPECT_FALSE(SpineShelfPlanner::makeTitle(output, sizeof(output), input[1].title, Rect{0, 0, 24, 100}));
  const char malformed[] = "bad\xC3\x28";
  EXPECT_FALSE(SpineShelfPlanner::makeTitle(output, sizeof(output), malformed, Rect{0, 0, 40, 100}));
  const char replacement[] = "bad\xEF\xBF\xBD";
  EXPECT_FALSE(SpineShelfPlanner::makeTitle(output, sizeof(output), replacement, Rect{0, 0, 40, 100}));
}

TEST(SpineShelfPlanner, GenericTitlesUseAvailableLengthBeforeTruncating) {
  char output[40]{};
  const char title[] = "A longer title that should use the full spine length";
  ASSERT_TRUE(SpineShelfPlanner::makeTitle(output, sizeof(output), title, Rect{0, 0, 42, 180}));
  EXPECT_GT(std::strlen(output), 11u);
}

TEST(SpineShelfPlanner, BookishTitlesUseMoreOfTheAvailableSpineLength) {
  char originalTitle[40]{};
  char bookishTitle[40]{};
  Book original{"/books/long-title.epub", "A long title that should use more of the spine height", 0, ""};
  Book bookish = original;
  bookish.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
  const Rect spine{20, 30, 42, 180};

  ASSERT_TRUE(SpineShelfPlanner::makeBookTitle(originalTitle, sizeof(originalTitle), original, spine));
  ASSERT_TRUE(SpineShelfPlanner::makeBookTitle(bookishTitle, sizeof(bookishTitle), bookish, spine));
  EXPECT_GT(std::strlen(bookishTitle), std::strlen(originalTitle));
  EXPECT_LT(std::strlen(bookishTitle), sizeof(bookishTitle));
  EXPECT_EQ(SpineShelfPlanner::bookishSpineGeometryFor(original, spine).valid(), false);
}

TEST(SpineShelfPlanner, BookishGeometryReservesPaperBindingAndPageEdgeSpace) {
  Book book{"/books/bookish-geometry.epub", "Geometry", 0, ""};
  book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
  const Rect spine{90, 33, 42, 128};
  const auto first = SpineShelfPlanner::bookishSpineGeometryFor(book, spine);
  const auto second = SpineShelfPlanner::bookishSpineGeometryFor(book, spine);
  ASSERT_TRUE(first.valid());
  EXPECT_EQ(first.paperTop.x, second.paperTop.x);
  EXPECT_EQ(first.paperTop.y, second.paperTop.y);
  EXPECT_EQ(first.titleFace.x, second.titleFace.x);
  EXPECT_EQ(first.titleFace.y, second.titleFace.y);
  EXPECT_EQ(first.pageEdge.x, second.pageEdge.x);
  EXPECT_EQ(first.ornamentVariant, second.ornamentVariant);
  EXPECT_GE(first.paperTop.x, spine.x);
  EXPECT_LT(first.paperTop.x + first.paperTop.width, first.pageEdge.x);
  EXPECT_GE(first.titleFace.x, spine.x + 7);
  EXPECT_LT(first.titleFace.x + first.titleFace.width - 1, first.pageEdge.x);
  EXPECT_GT(first.titleFace.y, first.paperTop.y + first.paperTop.height);
  EXPECT_LE(first.titleFace.y + first.titleFace.height, spine.y + spine.height - 17);

  const auto compact = SpineShelfPlanner::bookishSpineGeometryFor(book, Rect{0, 0, 28, 48});
  EXPECT_TRUE(compact.valid());
  EXPECT_GT(compact.titleFace.width, 0);
  EXPECT_GT(compact.titleFace.height, 0);
  EXPECT_FALSE(SpineShelfPlanner::bookishSpineGeometryFor(book, Rect{0, 0, 27, 128}).valid());
}

TEST(SpineShelfPlanner, SpineFinishAndShadeAreStablePerBookIdentity) {
  Book book{"/books/quiet-harbor.epub", "Quiet Harbor", 0, "Author"};
  book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
  book.spineFinish = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated);
  const Book sameBook = book;

  EXPECT_EQ(SpineShelfPlanner::spineFinishFor(book), SpineShelfPlanner::SpineFinish::Illustrated);
  EXPECT_EQ(SpineShelfPlanner::spineFinishShadeFor(book), SpineShelfPlanner::spineFinishShadeFor(sameBook));
  EXPECT_EQ(SpineShelfPlanner::spineFinishHasIllustration(book),
            SpineShelfPlanner::spineFinishHasIllustration(sameBook));

  const auto light = SpineFinishPalette::pattern(1, SpineShelfPlanner::stableHash(book, 61));
  const auto medium = SpineFinishPalette::pattern(2, SpineShelfPlanner::stableHash(book, 61));
  auto bitCount = [](uint16_t mask) {
    uint8_t count = 0;
    while (mask != 0) {
      count += static_cast<uint8_t>(mask & 1u);
      mask >>= 1;
    }
    return count;
  };
  EXPECT_EQ(bitCount(light.mask), 1);
  EXPECT_EQ(bitCount(medium.mask), 2);
  bool sawLightBody = false;
  bool sawMediumBody = false;
  for (unsigned int index = 0; index < 64; ++index) {
    const std::string identity = "/books/identity-" + std::to_string(index) + ".epub";
    book.key = identity.c_str();
    const uint8_t shade = SpineShelfPlanner::spineFinishShadeFor(book);
    sawLightBody = sawLightBody || shade == 0;
    sawMediumBody = sawMediumBody || shade == 1;
  }
  EXPECT_TRUE(sawLightBody);
  EXPECT_TRUE(sawMediumBody);
  bool sawCleanBody = false;
  for (unsigned int index = 0; index < 64; ++index) {
    const std::string identity = "/books/body-shade-" + std::to_string(index) + ".epub";
    book.key = identity.c_str();
    const uint8_t shade = SpineShelfPlanner::spineFinishBodyShadeFor(book);
    sawCleanBody = sawCleanBody || shade == 0;
    EXPECT_EQ(shade, SpineShelfPlanner::spineFinishBodyShadeFor(book));
  }
  EXPECT_TRUE(sawCleanBody);
  for (const bool darkMode : {false, true}) {
    for (const bool outputBlack : {false, true}) {
      EXPECT_EQ(SpineFinishPalette::inputStateForOutput(outputBlack, darkMode) != darkMode, outputBlack);
    }
  }
}

TEST(SpineShelfPlanner, DecorationStyleSpineFinishAndAppearanceStayIndependent) {
  const Rect bounds{0, 0, 788, 280};
  auto input = books();
  const auto verifyLayout = [&](const auto& buildPage, const uint8_t decoration, const uint8_t appearance) {
    std::array<bool, 10> expectedCovers{};
    std::array<Rect, 10> expectedRects{};
    size_t expectedCount = 0;
    bool haveExpectedLayout = false;

    for (uint8_t style = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Classic);
         style <= static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated); ++style) {
      for (auto& book : input) {
        book.decorationStyle = decoration;
        book.appearance = static_cast<SpineShelfPlanner::Appearance>(appearance);
        book.spineFinish = style;
      }

      const auto page = buildPage();
      bool sawSpine = false;
      bool sawCover = false;
      for (size_t slot = 0; slot < page.itemCount; ++slot) {
        const auto& planned = page.slots[slot];
        EXPECT_EQ(SpineShelfPlanner::isBookish(input[planned.itemIndex]),
                  decoration == static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish));
        EXPECT_EQ(SpineShelfPlanner::spineFinishFor(input[planned.itemIndex]),
                  static_cast<SpineShelfPlanner::SpineFinish>(style));
        sawCover = sawCover || planned.cover;
        sawSpine = sawSpine || !planned.cover;
        if (!haveExpectedLayout) {
          expectedCovers[planned.itemIndex] = planned.cover;
          expectedRects[planned.itemIndex] = planned.rect;
        } else {
          EXPECT_EQ(planned.cover, expectedCovers[planned.itemIndex]);
          const auto& expected = expectedRects[planned.itemIndex];
          EXPECT_EQ(planned.rect.x, expected.x);
          EXPECT_EQ(planned.rect.y, expected.y);
          EXPECT_EQ(planned.rect.width, expected.width);
          EXPECT_EQ(planned.rect.height, expected.height);
        }
      }
      if (!haveExpectedLayout) {
        expectedCount = page.itemCount;
        haveExpectedLayout = true;
      } else {
        EXPECT_EQ(page.itemCount, expectedCount);
      }

      if (appearance == static_cast<uint8_t>(SpineShelfPlanner::Appearance::AllSpines)) {
        EXPECT_FALSE(sawCover);
        EXPECT_TRUE(sawSpine);
      } else if (appearance == static_cast<uint8_t>(SpineShelfPlanner::Appearance::CoversOnly)) {
        EXPECT_TRUE(sawCover);
        EXPECT_FALSE(sawSpine);
      } else {
        EXPECT_TRUE(sawCover);
        EXPECT_TRUE(sawSpine);
      }
    }
  };

  for (uint8_t decoration = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Balanced);
       decoration <= static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish); ++decoration) {
    for (uint8_t appearance = static_cast<uint8_t>(SpineShelfPlanner::Appearance::AllSpines);
         appearance <= static_cast<uint8_t>(SpineShelfPlanner::Appearance::CoversOnly); ++appearance) {
      verifyLayout([&]() { return SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds); },
                   decoration, appearance);
      verifyLayout([&]() { return SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds); },
                   decoration, appearance);
      verifyLayout([&]() { return SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds); },
                   decoration, appearance);
    }
  }
}

TEST(SpineShelfPlanner, SpineFinishesKeepOneTwoAndThreeRowGeometryAcrossDecorations) {
  const Rect bounds{0, 0, 480, 300};
  std::array<Book, 6> input{};
  for (auto& book : input) {
    book.key = "/books/preserved.epub";
    book.title = "Preserved";
    book.author = "Author";
  }
  const auto geometryMatches = [](const auto& candidate, const auto& expected) {
    if (candidate.itemCount != expected.itemCount) return false;
    for (size_t slot = 0; slot < candidate.itemCount; ++slot) {
      const auto& a = candidate.slots[slot].rect;
      const auto& b = expected.slots[slot].rect;
      if (a.x != b.x || a.y != b.y || a.width != b.width || a.height != b.height ||
          candidate.slots[slot].cover != expected.slots[slot].cover)
        return false;
    }
    return true;
  };

  for (uint8_t decoration = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Balanced);
       decoration <= static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish); ++decoration) {
    for (auto& book : input) {
      book.decorationStyle = decoration;
      book.spineFinish = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Classic);
    }
    const auto classic = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
    const auto classicTwo = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
    const auto classicThree = SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds);
    for (uint8_t style = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Classic);
         style <= static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated); ++style) {
      for (auto& book : input) book.spineFinish = style;
      EXPECT_TRUE(geometryMatches(SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds), classic));
      EXPECT_TRUE(geometryMatches(SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds),
                                  classicTwo));
      EXPECT_TRUE(geometryMatches(SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds),
                                  classicThree));
    }
  }
}

TEST(SpineShelfPlanner, IllustratedPanelLeavesRoomForTheTitle) {
  Book book{"/books/illustrated.epub", "Illustrated", 0, "Author"};
  book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
  book.spineFinish = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated);
  const Rect spine{10, 10, 44, 180};
  for (unsigned int index = 0; index < 128; ++index) {
    const std::string key = "/books/illustrated-" + std::to_string(index) + ".epub";
    book.key = key.c_str();
    const auto finish = SpineShelfPlanner::spineFinishGeometryFor(book, spine);
    if (!finish.hasPicturePanel()) continue;
    if (finish.omitTitle) {
      EXPECT_FALSE(finish.hasTitleFace());
      continue;
    }
    const auto geometry = SpineShelfPlanner::bookishSpineGeometryFor(book, spine);
    ASSERT_GT(geometry.picturePanel.width, 0);
    EXPECT_GE(geometry.picturePanel.width, 18);
    EXPECT_GE(geometry.picturePanel.height, 24);
    if (SpineShelfPlanner::spineFinishGeometryFor(book, spine).usesFullSpineArtwork()) {
      EXPECT_TRUE(SpineShelfPlanner::spineFinishGeometryFor(book, spine).titleTreatment.contains(
          geometry.titleFace.x + geometry.titleFace.width / 2, geometry.titleFace.y + 1));
    } else {
      const bool titleBeforePanel = geometry.titleFace.y + geometry.titleFace.height <= geometry.picturePanel.y;
      const bool panelBeforeTitle = geometry.picturePanel.y + geometry.picturePanel.height <= geometry.titleFace.y;
      EXPECT_TRUE(titleBeforePanel || panelBeforeTitle);
    }
    return;
  }
  FAIL() << "test identities did not select an illustration";
}

TEST(SpineShelfPlanner, IllustratedFinishPanelIsAvailableForEveryDecoration) {
  Book book{nullptr, "Illustrated", 0, "Author"};
  book.spineFinish = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated);
  const Rect spine{10, 10, 44, 180};
  for (uint8_t decoration = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Balanced);
       decoration <= static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish); ++decoration) {
    book.decorationStyle = decoration;
    bool sawPanel = false;
    for (unsigned int index = 0; index < 128 && !sawPanel; ++index) {
      const std::string key = "/books/illustrated-" + std::to_string(index) + ".epub";
      book.key = key.c_str();
      const auto geometry = SpineShelfPlanner::spineFinishGeometryFor(book, spine);
      sawPanel = SpineShelfPlanner::spineFinishHasIllustration(book) && geometry.hasPicturePanel();
      if (sawPanel) {
        EXPECT_GE(geometry.picturePanel.width, 18);
        EXPECT_GE(geometry.picturePanel.height, 24);
      }
    }
    EXPECT_TRUE(sawPanel) << "decoration=" << static_cast<int>(decoration);
  }
}

TEST(SpineShelfPlanner, IllustratedArtworkPlacementIsStableAndVaried) {
  Book book{nullptr, "Illustrated", 0, "Author"};
  book.spineFinish = static_cast<uint8_t>(SpineShelfPlanner::SpineFinish::Illustrated);
  const Rect spine{10, 10, 44, 180};
  std::array<bool, 5> seen{};
  bool sawTextOnly = false;
  bool sawArtOnly = false;
  for (unsigned int index = 0; index < 512; ++index) {
    const std::string key = "/books/artwork-placement-" + std::to_string(index) + ".epub";
    book.key = key.c_str();
    const auto geometry = SpineShelfPlanner::spineFinishGeometryFor(book, spine);
    if (!geometry.hasPicturePanel()) {
      sawTextOnly = true;
      continue;
    }
    const auto again = SpineShelfPlanner::spineFinishGeometryFor(book, spine);
    EXPECT_EQ(geometry.artworkPlacement, again.artworkPlacement);
    EXPECT_EQ(geometry.picturePanel.x, again.picturePanel.x);
    EXPECT_EQ(geometry.picturePanel.y, again.picturePanel.y);
    EXPECT_EQ(geometry.picturePanel.width, again.picturePanel.width);
    EXPECT_EQ(geometry.picturePanel.height, again.picturePanel.height);
    seen[static_cast<size_t>(geometry.artworkPlacement)] = true;
    if (geometry.omitTitle) {
      sawArtOnly = true;
      EXPECT_FALSE(geometry.hasTitleFace());
      continue;
    }
    ASSERT_TRUE(geometry.hasTitleFace());
    if (geometry.usesFullSpineArtwork()) {
      EXPECT_TRUE(geometry.titleTreatment.contains(geometry.titleFace.x + geometry.titleFace.width / 2,
                                                    geometry.titleFace.y + 1));
      EXPECT_EQ(geometry.picturePanel.width, spine.width - 2);
      EXPECT_EQ(geometry.picturePanel.height, spine.height - 2);
    } else {
      const bool titleBeforePanel = geometry.titleFace.y + geometry.titleFace.height <= geometry.picturePanel.y;
      const bool panelBeforeTitle = geometry.picturePanel.y + geometry.picturePanel.height <= geometry.titleFace.y;
      EXPECT_TRUE(titleBeforePanel || panelBeforeTitle);
    }
  }
  for (size_t placement = 0; placement < seen.size(); ++placement) {
    EXPECT_TRUE(seen[placement]) << "placement=" << placement;
  }
  EXPECT_TRUE(sawTextOnly);
  EXPECT_TRUE(sawArtOnly);
}

TEST(SpineShelfPlanner, RotatedTitleCenteringUsesVisibleGlyphBounds) {
  SpineShelfPlanner::RotatedInkBounds ink{};
  SpineShelfPlanner::includeRotatedGlyphInk(ink, 0, 0, 12, -2, 9, 5, 8);
  SpineShelfPlanner::includeRotatedGlyphInk(ink, 0, -9, 12, 1, 3, 4, 7);
  ASSERT_TRUE(ink.valid());
  const Rect face{10, 20, 36, 120};
  const int inkWidth = ink.maxX - ink.minX + 1;
  const int inkHeight = ink.maxY - ink.minY + 1;
  const int baselineX = SpineShelfPlanner::centeredRotatedBaselineX(face, ink);
  const int baselineY = SpineShelfPlanner::centeredRotatedBaselineY(face, ink);

  EXPECT_EQ(baselineX + ink.minX, face.x + (face.width - inkWidth) / 2);
  EXPECT_EQ(baselineY + ink.minY, face.y + (face.height - inkHeight) / 2);
  EXPECT_EQ(inkWidth, 13);
  EXPECT_EQ(inkHeight, 16);
}

TEST(SpineShelfPlanner, RotatedTitleFallbackAccountsForBaselineOrigin) {
  const Rect face{10, 20, 60, 140};
  const SpineShelfPlanner::RotatedInkBounds unavailable{};
  const int baselineX = SpineShelfPlanner::centeredRotatedBaselineX(face, unavailable, 12);
  const int baselineY = SpineShelfPlanner::centeredRotatedBaselineY(face, unavailable, 80);
  EXPECT_EQ(baselineX, 34);
  EXPECT_EQ(baselineY, 130);
  EXPECT_EQ(baselineY - 80, face.y + (face.height - 80) / 2);
}

TEST(SpineShelfPlanner, BookishBooksUseAVisibleButBoundedSizeRange) {
  auto input = books();
  int minimumWidth = 1000;
  int maximumWidth = 0;
  int minimumHeight = 1000;
  int maximumHeight = 0;
  for (auto& book : input) {
    book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
    book.appearance = SpineShelfPlanner::Appearance::AllSpines;
    minimumWidth = std::min(minimumWidth, SpineShelfPlanner::bookWidth(book, Rect{0, 0, 480, 280}));
    maximumWidth = std::max(maximumWidth, SpineShelfPlanner::bookWidth(book, Rect{0, 0, 480, 280}));
    minimumHeight = std::min(minimumHeight, SpineShelfPlanner::bookHeight(book, Rect{0, 0, 480, 280}));
    maximumHeight = std::max(maximumHeight, SpineShelfPlanner::bookHeight(book, Rect{0, 0, 480, 280}));
  }
  EXPECT_GE(maximumWidth - minimumWidth, 20);
  EXPECT_GE(maximumHeight - minimumHeight, 24);
}

TEST(SpineShelfPlanner, ArabicMetadataTitleStaysArabicAndOnlyEmptyMetadataUsesFilename) {
  char output[64]{};
  const char arabicTitle[] =
      "\xD8\xA7\xD9\x84\xD9\x82\xD8\xB1\xD8\xA2\xD9\x86 \xD8\xA7\xD9\x84\xD9\x83\xD8\xB1\xD9\x8A\xD9\x85";
  const Book arabicBook{"/books/quran.epub", arabicTitle, 0, ""};
  ASSERT_TRUE(SpineShelfPlanner::makeBookTitle(output, sizeof(output), arabicBook, Rect{0, 0, 42, 180}));
  EXPECT_EQ(std::strncmp(output, arabicTitle, 6), 0);
  EXPECT_EQ(std::strstr(output, "quran"), nullptr);
  EXPECT_EQ(std::strstr(output, "\xEF\xBF\xBD"), nullptr);

  const Book emptyMetadata{"/books/quran.epub", "", 0, ""};
  ASSERT_TRUE(SpineShelfPlanner::makeBookTitle(output, sizeof(output), emptyMetadata, Rect{0, 0, 42, 180}));
  EXPECT_STREQ(output, "quran");

  const char malformed[] = "bad\xC3\x28";
  const Book malformedMetadata{"/books/quran.epub", malformed, 0, ""};
  ASSERT_TRUE(SpineShelfPlanner::makeBookTitle(output, sizeof(output), malformedMetadata, Rect{0, 0, 42, 180}));
  EXPECT_STREQ(output, "quran");
}

TEST(SpineShelfPlanner, AuthorsFitOnlyWhenThereIsSafeVerticalRoom) {
  char output[32]{};
  EXPECT_TRUE(SpineShelfPlanner::makeAuthor(output, sizeof(output), "A. Writer", Rect{0, 0, 42, 180}));
  EXPECT_FALSE(SpineShelfPlanner::makeAuthor(output, sizeof(output), "A. Writer", Rect{0, 0, 30, 180}));
  const char malformed[] = "\xC3\x28writer";
  EXPECT_FALSE(SpineShelfPlanner::makeAuthor(output, sizeof(output), malformed, Rect{0, 0, 42, 180}));
  const char replacement[] = "\xEF\xBF\xBDwriter";
  EXPECT_FALSE(SpineShelfPlanner::makeAuthor(output, sizeof(output), replacement, Rect{0, 0, 42, 180}));
}

TEST(SpineShelfPlanner, BindingStylesAreStableAndBounded) {
  const auto input = books();
  for (const auto& book : input) {
    const auto first = SpineShelfPlanner::styleFor(book);
    const auto second = SpineShelfPlanner::styleFor(book);
    EXPECT_EQ(first, second);
    EXPECT_LE(static_cast<uint8_t>(first), static_cast<uint8_t>(SpineShelfPlanner::SpineStyle::OldLibrary));
  }
}

TEST(SpineShelfPlanner, TonesAreDeterministicAndBounded) {
  const auto input = books();
  bool sawWhite = false;
  bool sawLightGray = false;
  bool sawDarkGray = false;
  for (const auto& book : input) {
    const auto first = SpineShelfPlanner::toneFor(book);
    const auto second = SpineShelfPlanner::toneFor(book);
    EXPECT_EQ(first, second);
    EXPECT_LE(static_cast<uint8_t>(first), static_cast<uint8_t>(SpineShelfPlanner::SpineTone::DarkGray));
    sawWhite = sawWhite || first == SpineShelfPlanner::SpineTone::White;
    sawLightGray = sawLightGray || first == SpineShelfPlanner::SpineTone::LightGray;
    sawDarkGray = sawDarkGray || first == SpineShelfPlanner::SpineTone::DarkGray;
  }
  EXPECT_TRUE(sawWhite);
  EXPECT_TRUE(sawLightGray);
  EXPECT_TRUE(sawDarkGray);
}

TEST(SpineShelfPlanner, PageEdgeDetailIsStableBoundedAndDecorationAware) {
  SpineShelfPlanner::Book book{};
  book.key = "/books/page-edge.epub";
  book.visualSeed = 0x1a2b3c4du;
  const Rect spine{100, 30, 28, 72};

  book.decorationStyle = 1;
  const auto subtle = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  const auto subtleAgain = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  EXPECT_EQ(subtle.notchCount, 1);
  EXPECT_EQ(subtle.seam.width, 0);
  EXPECT_EQ(subtle.pageBlock.x, spine.x + spine.width - 5);
  EXPECT_EQ(subtle.pageBlock.y, spine.y + 8);
  EXPECT_EQ(subtle.pageBlock.width, 5);
  EXPECT_GE(subtle.textureStep, 5);
  EXPECT_EQ(subtle.leanTopOffset, subtleAgain.leanTopOffset);
  EXPECT_LE(std::abs(subtle.leanTopOffset), 2);
  EXPECT_EQ(subtle.notches[0].x, subtleAgain.notches[0].x);
  EXPECT_EQ(subtle.notches[0].y, subtleAgain.notches[0].y);

  book.decorationStyle = 0;
  const auto balanced = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  EXPECT_EQ(balanced.notchCount, 2);
  EXPECT_EQ(balanced.seam.width, 1);
  EXPECT_EQ(balanced.seam.height, spine.height - 16);

  book.decorationStyle = 2;
  const auto expressive = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  EXPECT_EQ(expressive.notchCount, 4);
  EXPECT_EQ(expressive.seam.width, 1);

  book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
  const auto bookish = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  const auto bookishAgain = SpineShelfPlanner::pageEdgeGeometryFor(book, spine);
  EXPECT_EQ(bookish.notchCount, 4);
  EXPECT_EQ(bookish.pageBlock.width, 8);
  EXPECT_EQ(bookish.textureStep, 5);
  EXPECT_EQ(bookish.leanTopOffset, bookishAgain.leanTopOffset);
  EXPECT_LE(std::abs(bookish.leanTopOffset), 3);
  EXPECT_EQ(bookish.notches[3].y, bookishAgain.notches[3].y);

  const auto expectInsideSpine = [&spine](const SpineShelfPlanner::PageEdgeGeometry& geometry) {
    for (uint8_t index = 0; index < geometry.notchCount; ++index) {
      const auto& notch = geometry.notches[index];
      EXPECT_GE(notch.x, spine.x + spine.width - 8);
      EXPECT_LE(notch.x + notch.width, spine.x + spine.width - 4);
      EXPECT_GE(notch.y, spine.y + 8);
      EXPECT_LE(notch.y + notch.height, spine.y + spine.height - 8);
      EXPECT_GT(notch.x, spine.x + spine.width / 2);
    }
    if (geometry.seam.width > 0) {
      EXPECT_GE(geometry.seam.x, spine.x + spine.width - 8);
      EXPECT_LT(geometry.seam.x + geometry.seam.width, spine.x + spine.width);
      EXPECT_GE(geometry.seam.y, spine.y + 8);
      EXPECT_LE(geometry.seam.y + geometry.seam.height, spine.y + spine.height - 8);
    }
    EXPECT_GE(geometry.pageBlock.x, spine.x + spine.width - 8);
    EXPECT_LE(geometry.pageBlock.x + geometry.pageBlock.width, spine.x + spine.width);
    EXPECT_GE(geometry.pageBlock.y, spine.y + 8);
    EXPECT_LE(geometry.pageBlock.y + geometry.pageBlock.height, spine.y + spine.height - 8);
    EXPECT_GE(geometry.textureStep, 5);
    EXPECT_LE(std::abs(geometry.leanTopOffset), 2);
  };
  expectInsideSpine(subtle);
  expectInsideSpine(balanced);
  expectInsideSpine(expressive);

  // Bookish may lean by three pixels, while all of its page and binding
  // details still stay inside the original hit rectangle.
  for (uint8_t index = 0; index < bookish.notchCount; ++index) {
    EXPECT_GE(bookish.notches[index].x, spine.x + spine.width - 8);
    EXPECT_LE(bookish.notches[index].x + bookish.notches[index].width, spine.x + spine.width - 4);
    EXPECT_GE(bookish.notches[index].y, spine.y + 8);
    EXPECT_LE(bookish.notches[index].y + bookish.notches[index].height, spine.y + spine.height - 8);
  }
  EXPECT_GE(bookish.pageBlock.x, spine.x + spine.width - 8);
  EXPECT_LE(bookish.pageBlock.x + bookish.pageBlock.width, spine.x + spine.width);

  EXPECT_EQ(SpineShelfPlanner::pageEdgeGeometryFor(book, Rect{0, 0, 27, 120}).notchCount, 0);
  EXPECT_EQ(SpineShelfPlanner::pageEdgeGeometryFor(book, Rect{0, 0, 28, 47}).notchCount, 0);
  EXPECT_EQ(SpineShelfPlanner::pageEdgeGeometryFor(book, Rect{0, 0, 28, 48}).notchCount, 4);
}

TEST(SpineShelfPlanner, BookishDecorationIsStableAcrossOneTwoAndThreeRowShelves) {
  auto input = books();
  for (auto& book : input) {
    book.decorationStyle = static_cast<uint8_t>(SpineShelfPlanner::DecorationStyle::Bookish);
    book.appearance = SpineShelfPlanner::Appearance::SpinesAndCovers;
  }

  const Rect oneRowBounds{0, 0, 788, 280};
  const auto oneRow = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, oneRowBounds);
  const auto oneRowAgain = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, oneRowBounds);
  ASSERT_GT(oneRow.itemCount, 0);
  EXPECT_EQ(oneRow.itemCount, oneRowAgain.itemCount);
  EXPECT_TRUE(SpineShelfPlanner::isBookish(input[0]));
  EXPECT_EQ(oneRow.plant.visible, oneRowAgain.plant.visible);
  for (size_t index = 0; index < oneRow.itemCount; ++index) {
    EXPECT_EQ(oneRow.slots[index].rect.x, oneRowAgain.slots[index].rect.x);
    EXPECT_EQ(oneRow.slots[index].rect.y, oneRowAgain.slots[index].rect.y);
    EXPECT_EQ(oneRow.slots[index].cover, oneRowAgain.slots[index].cover);
  }

  const Rect twoRowBounds{0, 0, 480, 300};
  const auto twoRow = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, twoRowBounds);
  const auto twoRowAgain = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, twoRowBounds);
  ASSERT_GT(twoRow.itemCount, 0);
  EXPECT_EQ(twoRow.itemCount, twoRowAgain.itemCount);
  bool sawBookend = false;
  for (size_t row = 0; row < 2; ++row) {
    EXPECT_EQ(twoRow.plants[row].visible, twoRowAgain.plants[row].visible);
    for (size_t side = 0; side < 2; ++side) {
      EXPECT_EQ(twoRow.bookends[row][side].visible, twoRowAgain.bookends[row][side].visible);
      sawBookend = sawBookend || twoRow.bookends[row][side].visible;
    }
  }
  EXPECT_TRUE(sawBookend);

  std::array<Book, 30> manyBooks{};
  for (size_t index = 0; index < manyBooks.size(); ++index) {
    manyBooks[index] = input[index % input.size()];
    manyBooks[index].key = index % 2 == 0 ? "bookish-many-a" : "bookish-many-b";
    manyBooks[index].appearance = SpineShelfPlanner::Appearance::AllSpines;
  }
  const Rect threeRowBounds{4, 0, 480, 300};
  const auto threeRow = SpineShelfPlanner::threeRowPageForSelection(
      manyBooks.data(), manyBooks.size(), 0, threeRowBounds);
  const auto threeRowAgain = SpineShelfPlanner::threeRowPageForSelection(
      manyBooks.data(), manyBooks.size(), 0, threeRowBounds);
  ASSERT_GT(threeRow.itemCount, 0);
  EXPECT_EQ(threeRow.itemCount, threeRowAgain.itemCount);
  for (size_t row = 0; row < 3; ++row) {
    EXPECT_EQ(threeRow.plants[row].visible, threeRowAgain.plants[row].visible);
    for (size_t side = 0; side < 2; ++side) {
      EXPECT_EQ(threeRow.bookends[row][side].visible, threeRowAgain.bookends[row][side].visible);
      if (!threeRow.bookends[row][side].visible) continue;
      const auto& rect = threeRow.bookends[row][side].rect;
      EXPECT_GE(rect.x, threeRowBounds.x);
      EXPECT_LE(rect.x + rect.width, threeRowBounds.x + threeRowBounds.width);
    }
  }
}

TEST(SpineShelfPlanner, EmptyAndSmallCollectionsRemainBounded) {
  const auto input = books();
  const Page empty = SpineShelfPlanner::pageForSelection(input.data(), 0, 0, kWideShelf);
  EXPECT_EQ(empty.itemCount, 0);
  EXPECT_EQ(empty.pageCount, 0);
  const Page one = SpineShelfPlanner::pageForSelection(input.data(), 1, 0, kWideShelf);
  ASSERT_EQ(one.itemCount, 1);
  EXPECT_EQ(one.pageCount, 1);
  EXPECT_EQ(SpineShelfPlanner::nextPageStart(input.data(), 1, 0, kWideShelf), 0u);
  EXPECT_EQ(SpineShelfPlanner::previousPageStart(input.data(), 1, 0, kWideShelf), 0u);
}

TEST(SpineShelfPlanner, PlantPlacementIsDeterministicAndNeverOverlapsBooks) {
  const auto input = books();
  const Page first = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, kWideShelf);
  const Page second = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, kWideShelf);
  EXPECT_EQ(first.plant.visible, second.plant.visible);
  if (!first.plant.visible) return;
  EXPECT_EQ(first.plant.rect.x, second.plant.rect.x);
  EXPECT_EQ(first.plant.rect.y, second.plant.rect.y);
  for (size_t i = 0; i < first.itemCount; ++i) {
    const auto& bookRect = first.slots[i].rect;
    const bool separated = first.plant.rect.x + first.plant.rect.width <= bookRect.x ||
                           bookRect.x + bookRect.width <= first.plant.rect.x;
    EXPECT_TRUE(separated);
  }
}

TEST(SpineShelfPlanner, TwoRowShelfIsDeterministicAndUsesTwoRows) {
  const auto input = books();
  const Rect bounds{0, 0, 300, 300};
  const auto first = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  const auto second = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_EQ(first.itemCount, 10);
  ASSERT_EQ(first.itemCount, second.itemCount);
  const auto topShelf = SpineShelfPlanner::twoRowShelfRect(first, bounds, 0);
  const auto bottomShelf = SpineShelfPlanner::twoRowShelfRect(first, bounds, 1);
  bool sawTop = false;
  bool sawBottom = false;
  for (size_t i = 0; i < first.itemCount; ++i) {
    EXPECT_EQ(first.slots[i].rect.x, second.slots[i].rect.x);
    EXPECT_EQ(first.slots[i].rect.y, second.slots[i].rect.y);
    EXPECT_TRUE(first.slots[i].rect.contains(first.slots[i].rect.x, first.slots[i].rect.y));
    if (first.slots[i].rect.y + first.slots[i].rect.height <= topShelf.y) sawTop = true;
    if (first.slots[i].rect.y + first.slots[i].rect.height <= bottomShelf.y &&
        first.slots[i].rect.y >= topShelf.y) sawBottom = true;
  }
  EXPECT_TRUE(sawTop);
  EXPECT_TRUE(sawBottom);
  EXPECT_LT(topShelf.y, bottomShelf.y);
  EXPECT_EQ(topShelf.height, SpineShelfPlanner::TWO_ROW_SHELF_HEIGHT);
  EXPECT_EQ(bottomShelf.height, SpineShelfPlanner::TWO_ROW_SHELF_HEIGHT);
  EXPECT_EQ(topShelf.x, bounds.x);
  EXPECT_EQ(topShelf.width, bounds.width);
  EXPECT_EQ(bottomShelf.x, bounds.x);
  EXPECT_EQ(bottomShelf.width, bounds.width);
}

TEST(SpineShelfPlanner, TwoRowSpinesStayThinAndInsideTheBoundedShelves) {
  const auto input = books();
  const Rect bounds{0, 0, 300, 300};
  const auto page = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_EQ(page.itemCount, 10);
  const auto topShelf = SpineShelfPlanner::twoRowShelfRect(page, bounds, 0);
  const auto bottomShelf = SpineShelfPlanner::twoRowShelfRect(page, bounds, 1);
  for (size_t i = 0; i < page.itemCount; ++i) {
    EXPECT_GE(page.slots[i].rect.width, SpineShelfPlanner::TWO_ROW_MIN_BOOK_WIDTH);
    EXPECT_LE(page.slots[i].rect.width, SpineShelfPlanner::TWO_ROW_MAX_BOOK_WIDTH);
    EXPECT_GT(page.slots[i].rect.height, 0);
    const bool topRow = page.slots[i].rect.y + page.slots[i].rect.height <= topShelf.y;
    EXPECT_LE(page.slots[i].rect.y + page.slots[i].rect.height, (topRow ? topShelf : bottomShelf).y);
  }
  const auto lowerShelf = SpineShelfPlanner::twoRowShelfRect(page, bounds, 1);
  EXPECT_LE(lowerShelf.y + lowerShelf.height, bounds.y + bounds.height);
}

TEST(SpineShelfPlanner, TwoRowCentersEachPopulatedRowAndOmitsEmptyShelf) {
  const auto input = books();
  const Rect bounds{0, 0, 480, 300};
  const auto page = SpineShelfPlanner::twoRowPageForSelection(input.data(), 3, 0, bounds);
  ASSERT_EQ(page.itemCount, 3);
  const int shelfCenter = bounds.x + bounds.width / 2;
  size_t topCount = 0;
  while (topCount < page.itemCount && page.slots[topCount].rect.y + page.slots[topCount].rect.height <=
                                           SpineShelfPlanner::twoRowShelfRect(page, bounds, 0).y) {
    ++topCount;
  }
  ASSERT_GT(topCount, 0);
  const int topLeft = page.slots[0].rect.x;
  const int topRight = page.slots[topCount - 1].rect.x + page.slots[topCount - 1].rect.width;
  EXPECT_LE(std::abs((topLeft + topRight) / 2 - shelfCenter), 1);
  const auto topShelf = SpineShelfPlanner::twoRowShelfRect(page, bounds, 0);
  const auto bottomShelf = SpineShelfPlanner::twoRowShelfRect(page, bounds, 1);
  EXPECT_EQ(topShelf.width, bounds.width);
  EXPECT_EQ(bottomShelf.width, 0);
  EXPECT_EQ(bottomShelf.height, 0);
}

TEST(SpineShelfPlanner, TwoRowPlantIsDeterministicAndNeverOverlapsBooks) {
  const auto input = books();
  const Rect bounds{0, 0, 900, 300};
  const auto first = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  const auto second = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  for (size_t row = 0; row < 2; ++row) {
    EXPECT_EQ(first.plants[row].visible, second.plants[row].visible);
    if (!first.plants[row].visible) continue;
    EXPECT_EQ(first.plants[row].rect.x, second.plants[row].rect.x);
    for (size_t i = 0; i < first.itemCount; ++i) {
      const auto& bookRect = first.slots[i].rect;
      const auto shelf = SpineShelfPlanner::twoRowShelfRect(first, bounds, row);
      const bool sameRow = first.slots[i].rect.y + first.slots[i].rect.height <= shelf.y;
      if (!sameRow) continue;
      const bool separated = first.plants[row].rect.x + first.plants[row].rect.width <= bookRect.x ||
                             bookRect.x + bookRect.width <= first.plants[row].rect.x;
      EXPECT_TRUE(separated);
    }
  }
}

TEST(SpineShelfPlanner, TwoRowCapacityComesFromGeometryRatherThanTenBookCap) {
  // The evolved geometry can legitimately fit twenty books on this shelf.
  // Use enough books to exercise a real page boundary while still proving
  // that a page can hold more than the old ten-book limit.
  std::array<SpineShelfPlanner::Book, 40> input{};
  for (auto& book : input) book = {"same-width-book", "Title", 0, "Author"};

  const Rect bounds{0, 0, 480, 300};
  const auto page = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  EXPECT_GT(page.itemCount, SpineShelfPlanner::MAX_BOOKS);
  EXPECT_LE(page.itemCount, SpineShelfPlanner::TWO_ROW_SLOT_CAPACITY);
  EXPECT_GT(page.pageCount, 1);
}

TEST(SpineShelfPlanner, TwoRowShelfPaginatesAndPreservesHitSelection) {
  const auto input = books();
  const Rect bounds{0, 0, 180, 260};
  const auto first = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(first.itemCount, 0);
  EXPECT_GT(first.pageCount, 1);
  const size_t next = SpineShelfPlanner::twoRowNextPageStart(input.data(), input.size(), 0, bounds);
  ASSERT_GT(next, first.firstIndex);
  const auto nextPage = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), next, bounds);
  EXPECT_EQ(nextPage.firstIndex, next);
  EXPECT_EQ(SpineShelfPlanner::twoRowPreviousPageStart(input.data(), input.size(), next, bounds), 0u);
  for (size_t i = 0; i < nextPage.itemCount; ++i) {
    const auto& rect = nextPage.slots[i].rect;
    EXPECT_TRUE(rect.contains(rect.x, rect.y));
    EXPECT_FALSE(rect.contains(rect.x + rect.width, rect.y));
  }
}

TEST(SpineShelfPlanner, ThreeRowShelfUsesThreeBoundedRowsAndPaginates) {
  std::array<SpineShelfPlanner::Book, 60> input{};
  for (auto& book : input) book = {"three-row-book", "Title", 25, "Author"};
  const Rect bounds{4, 0, 480, 300};
  const auto first = SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds);
  const auto repeated = SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(first.itemCount, 0);
  EXPECT_EQ(first.itemCount, repeated.itemCount);
  EXPECT_LE(first.itemCount, SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY);

  int priorShelfY = -1;
  for (size_t row = 0; row < 3; ++row) {
    const auto shelf = SpineShelfPlanner::threeRowShelfRect(first, bounds, row);
    ASSERT_GT(shelf.height, 0);
    EXPECT_EQ(shelf.height, SpineShelfPlanner::THREE_ROW_SHELF_HEIGHT);
    EXPECT_GT(shelf.y, priorShelfY);
    priorShelfY = shelf.y;
    EXPECT_LE(shelf.y + shelf.height, bounds.y + bounds.height);
    bool found = false;
    for (size_t slot = 0; slot < first.itemCount; ++slot) {
      const auto& rect = first.slots[slot].rect;
      EXPECT_EQ(rect.x, repeated.slots[slot].rect.x);
      EXPECT_EQ(rect.y, repeated.slots[slot].rect.y);
      if (rect.y + rect.height <= shelf.y && rect.y >= bounds.y + static_cast<int>(row) * 70) found = true;
    }
    EXPECT_TRUE(found);
  }

  ASSERT_GT(first.pageCount, 1);
  const size_t next = SpineShelfPlanner::threeRowNextPageStart(input.data(), input.size(), 0, bounds);
  EXPECT_EQ(next, first.itemCount);
  const auto nextPage = SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), next, bounds);
  EXPECT_EQ(nextPage.firstIndex, next);
  EXPECT_EQ(SpineShelfPlanner::threeRowPreviousPageStart(input.data(), input.size(), next, bounds), 0u);
  EXPECT_EQ(SpineShelfPlanner::threeRowNextPageStart(input.data(), input.size(), nextPage.firstIndex, bounds),
            nextPage.pageNumber < nextPage.pageCount ? nextPage.firstIndex + nextPage.itemCount : 0u);
}

TEST(SpineShelfPlanner, ThreeRowSelectionPreservesFirstMiddleLastPartialAndClampedPages) {
  std::array<Book, 100> input{};
  for (auto& book : input) book = {"three-row-page-book", "Title", 25, "Author"};
  const Rect bounds{4, 0, 480, 300};
  const auto capacityProbe = SpineShelfPlanner::threeRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(capacityProbe.itemCount, 0);

  const size_t bookCount = static_cast<size_t>(capacityProbe.itemCount) * 2 + 1;
  ASSERT_LE(bookCount, input.size());
  const auto first = SpineShelfPlanner::threeRowPageForSelection(input.data(), bookCount, 0, bounds);
  ASSERT_EQ(first.firstIndex, 0u);
  EXPECT_EQ(first.pageNumber, 1);
  EXPECT_EQ(first.itemCount, capacityProbe.itemCount);

  const auto middle = SpineShelfPlanner::threeRowPageForSelection(input.data(), bookCount, first.itemCount, bounds);
  ASSERT_EQ(middle.firstIndex, first.itemCount);
  EXPECT_EQ(middle.pageNumber, 2);
  ASSERT_EQ(middle.itemCount, first.itemCount);

  const size_t lastStart = static_cast<size_t>(first.itemCount) + middle.itemCount;
  ASSERT_EQ(bookCount, lastStart + 1);
  const auto last = SpineShelfPlanner::threeRowPageForSelection(input.data(), bookCount, bookCount - 1, bounds);
  ASSERT_EQ(last.firstIndex, lastStart);
  EXPECT_EQ(last.itemCount, 1);
  EXPECT_EQ(last.pageNumber, 3);
  EXPECT_EQ(last.pageCount, 3);

  const auto clamped = SpineShelfPlanner::threeRowPageForSelection(input.data(), bookCount, bookCount + 10, bounds);
  EXPECT_EQ(clamped.firstIndex, last.firstIndex);
  EXPECT_EQ(clamped.itemCount, last.itemCount);
  EXPECT_EQ(clamped.pageNumber, last.pageNumber);
  EXPECT_EQ(clamped.pageCount, last.pageCount);
  ASSERT_EQ(clamped.itemCount, last.itemCount);
  for (size_t slot = 0; slot < last.itemCount; ++slot) {
    EXPECT_EQ(clamped.slots[slot].itemIndex, last.slots[slot].itemIndex);
    EXPECT_EQ(clamped.slots[slot].rect.x, last.slots[slot].rect.x);
    EXPECT_EQ(clamped.slots[slot].rect.y, last.slots[slot].rect.y);
    EXPECT_EQ(clamped.slots[slot].rect.width, last.slots[slot].rect.width);
    EXPECT_EQ(clamped.slots[slot].rect.height, last.slots[slot].rect.height);
    EXPECT_EQ(clamped.slots[slot].cover, last.slots[slot].cover);
  }

  SpineShelfPlanner::ThreeRowPage reused{};
  reused.firstIndex = 17;
  reused.itemCount = 42;
  reused.pageNumber = 90;
  reused.pageCount = 91;
  SpineShelfPlanner::threeRowPageForSelection(input.data(), bookCount, bookCount - 1, bounds, reused);
  EXPECT_EQ(reused.firstIndex, last.firstIndex);
  EXPECT_EQ(reused.itemCount, last.itemCount);
  EXPECT_EQ(reused.pageNumber, last.pageNumber);
  EXPECT_EQ(reused.pageCount, last.pageCount);
}

TEST(SpineShelfPlanner, ThreeRowEmptyAndPageLimitSelectionsKeepEmptyResultSemantics) {
  const Rect bounds{4, 0, 480, 300};
  SpineShelfPlanner::ThreeRowPage reused{};
  reused.firstIndex = 17;
  reused.itemCount = 8;
  reused.pageNumber = 3;
  reused.pageCount = 4;
  reused.slots[0].itemIndex = 9;
  reused.slots[0].cover = true;
  SpineShelfPlanner::threeRowPageForSelection(nullptr, 4, 0, bounds, reused);
  EXPECT_EQ(reused.firstIndex, 0u);
  EXPECT_EQ(reused.itemCount, 0);
  EXPECT_EQ(reused.pageNumber, 0);
  EXPECT_EQ(reused.pageCount, 0);
  EXPECT_EQ(reused.slots[0].itemIndex, 0u);
  EXPECT_FALSE(reused.slots[0].cover);

  const auto empty = SpineShelfPlanner::threeRowPageForSelection(nullptr, 0, 0, bounds);
  EXPECT_EQ(empty.itemCount, 0);
  EXPECT_EQ(empty.pageNumber, 0);
  EXPECT_EQ(empty.pageCount, 0);

  std::vector<Book> manyBooks(SpineShelfPlanner::THREE_ROW_SLOT_CAPACITY * 255 + 1,
                              Book{"many-three-row-books", "Title", 25, "Author"});
  const auto beyondPageLimit = SpineShelfPlanner::threeRowPageForSelection(
      manyBooks.data(), manyBooks.size(), manyBooks.size() - 1, bounds);
  EXPECT_EQ(beyondPageLimit.firstIndex, 0u);
  EXPECT_EQ(beyondPageLimit.itemCount, 0);
  EXPECT_EQ(beyondPageLimit.pageNumber, 0);
  EXPECT_EQ(beyondPageLimit.pageCount, 255);
}

TEST(SpineShelfPlanner, OneRowAppearanceModesKeepSpineAndCoverGeometrySeparate) {
  auto input = books();
  const Rect bounds{0, 0, 480, 300};
  const Page spines = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(spines.itemCount, 0);
  for (size_t i = 0; i < spines.itemCount; ++i) EXPECT_FALSE(spines.slots[i].cover);

  for (auto& book : input) book.appearance = SpineShelfPlanner::Appearance::CoversOnly;
  const Page covers = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(covers.itemCount, 0);
  EXPECT_LT(covers.itemCount, spines.itemCount);
  for (size_t i = 0; i < covers.itemCount; ++i) {
    EXPECT_TRUE(covers.slots[i].cover);
    const auto& rect = covers.slots[i].rect;
    EXPECT_LE(std::abs(rect.width * 3 - rect.height * 2), 3);
  }

  for (auto& book : input) book.appearance = SpineShelfPlanner::Appearance::SpinesAndCovers;
  const Page mixed = SpineShelfPlanner::pageForSelection(input.data(), input.size(), 0, bounds);
  bool sawSpine = false;
  bool sawCover = false;
  for (size_t i = 0; i < mixed.itemCount; ++i) {
    sawCover = sawCover || mixed.slots[i].cover;
    sawSpine = sawSpine || !mixed.slots[i].cover;
  }
  EXPECT_TRUE(sawSpine);
  EXPECT_TRUE(sawCover);
}

TEST(SpineShelfPlanner, TwoRowAppearanceModesPreserveBothRowsAndCoverFallbackGeometry) {
  std::array<Book, 24> input{};
  std::array<std::array<char, 12>, 24> keys{};
  for (size_t i = 0; i < input.size(); ++i) {
    std::snprintf(keys[i].data(), keys[i].size(), "book-%zu", i);
    input[i] = {keys[i].data(), "UTF-8 — café", 23, "Author"};
  }
  const Rect bounds{0, 0, 480, 300};
  const auto spines = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(spines.itemCount, 0);
  for (size_t i = 0; i < spines.itemCount; ++i) EXPECT_FALSE(spines.slots[i].cover);

  // A null prepared-thumbnail path models an unavailable cached cover. The
  // planner still produces bounded, selectable face-out slots; rendering owns
  // the placeholder fallback and never needs to inspect the book source.
  for (auto& book : input) book.appearance = SpineShelfPlanner::Appearance::CoversOnly;
  const auto covers = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  ASSERT_GT(covers.itemCount, 0);
  EXPECT_LT(covers.itemCount, spines.itemCount);
  for (size_t i = 0; i < covers.itemCount; ++i) {
    EXPECT_TRUE(covers.slots[i].cover);
    const auto& rect = covers.slots[i].rect;
    EXPECT_LE(std::abs(rect.width * 3 - rect.height * 2), 3);
    EXPECT_GT(rect.x, bounds.x - 1);
    EXPECT_LT(rect.x + rect.width, bounds.x + bounds.width + 1);
  }

  for (auto& book : input) book.appearance = SpineShelfPlanner::Appearance::SpinesAndCovers;
  const auto mixed = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  const auto repeatedMixed = SpineShelfPlanner::twoRowPageForSelection(input.data(), input.size(), 0, bounds);
  bool sawMixedSpine = false;
  bool sawMixedCover = false;
  ASSERT_EQ(mixed.itemCount, repeatedMixed.itemCount);
  for (size_t i = 0; i < mixed.itemCount; ++i) {
    EXPECT_EQ(mixed.slots[i].cover, repeatedMixed.slots[i].cover);
    EXPECT_EQ(mixed.slots[i].rect.x, repeatedMixed.slots[i].rect.x);
    sawMixedCover = sawMixedCover || mixed.slots[i].cover;
    sawMixedSpine = sawMixedSpine || !mixed.slots[i].cover;
  }
  EXPECT_TRUE(sawMixedSpine);
  EXPECT_TRUE(sawMixedCover);
}
