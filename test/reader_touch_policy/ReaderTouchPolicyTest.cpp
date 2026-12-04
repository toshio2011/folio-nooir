#include <gtest/gtest.h>

#include "activities/reader/ReaderTouchPolicy.h"

namespace {
using reader_touch_policy::Action;
using reader_touch_policy::Bindings;
using reader_touch_policy::Context;

constexpr int kWidth = 540;
constexpr int kHeight = 960;

Context enabledContext() { return {true, true, true, true, false, false}; }

TEST(ReaderTouchPolicy, TopEdgeDownRetainsLegacyReaderMenuShortcut) {
  EXPECT_EQ(Action::OpenReaderMenu, reader_touch_policy::classify(260, 40, 260, 220, kWidth, kHeight,
                                                                  enabledContext()));
}

TEST(ReaderTouchPolicy, DownwardSwipeElsewhereOpensFrontlightOnlyWhenCapable) {
  EXPECT_EQ(Action::OpenFrontlightPanel, reader_touch_policy::classify(260, 300, 260, 510, kWidth, kHeight,
                                                                       enabledContext()));
  auto context = enabledContext();
  context.frontlightCapable = false;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 300, 260, 510, kWidth, kHeight, context));
}

TEST(ReaderTouchPolicy, UpwardSwipeOpensMenuButBottomEdgeHomeKeepsPriority) {
  EXPECT_EQ(Action::OpenReaderMenu, reader_touch_policy::classify(260, 500, 260, 290, kWidth, kHeight,
                                                                  enabledContext()));
  EXPECT_EQ(Action::GoHome, reader_touch_policy::classify(260, 930, 260, 700, kWidth, kHeight,
                                                          enabledContext()));
}

TEST(ReaderTouchPolicy, LockAndUnsupportedContextsRejectAllGestures) {
  auto context = enabledContext();
  context.readerTouchEnabled = false;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 300, 260, 510, kWidth, kHeight, context));
  context = enabledContext();
  context.touchCapable = false;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 500, 260, 290, kWidth, kHeight, context));
  context = enabledContext();
  context.readerActive = false;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 500, 260, 290, kWidth, kHeight, context));
}

TEST(ReaderTouchPolicy, ModalOverlayAndDrawerOwnTheirInputBeforeReaderShortcuts) {
  auto context = enabledContext();
  context.modalActive = true;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 500, 260, 290, kWidth, kHeight, context));
  context = enabledContext();
  context.drawerOpen = true;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 300, 260, 510, kWidth, kHeight, context));
}

TEST(ReaderTouchPolicy, BindingsCanDisableShortcutsWithoutChangingLegacyMenuOrHome) {
  Bindings bindings;
  bindings.swipeUpOpensMenu = false;
  bindings.swipeDownOpensFrontlight = false;
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 500, 260, 290, kWidth, kHeight,
                                                        enabledContext(), bindings));
  EXPECT_EQ(Action::None, reader_touch_policy::classify(260, 300, 260, 510, kWidth, kHeight,
                                                        enabledContext(), bindings));
  EXPECT_EQ(Action::OpenReaderMenu, reader_touch_policy::classify(260, 40, 260, 220, kWidth, kHeight,
                                                                  enabledContext(), bindings));
  EXPECT_EQ(Action::GoHome, reader_touch_policy::classify(260, 930, 260, 700, kWidth, kHeight,
                                                          enabledContext(), bindings));
}

TEST(ReaderTouchPolicy, UsesLogicalOrientationDimensionsAndRejectsDiagonalNoise) {
  // Landscape coordinates arrive after renderer transformation, so dimensions are swapped too.
  EXPECT_EQ(Action::OpenFrontlightPanel, reader_touch_policy::classify(300, 150, 300, 390, 960, 540,
                                                                       enabledContext()));
  EXPECT_EQ(Action::None, reader_touch_policy::classify(100, 300, 360, 500, kWidth, kHeight,
                                                        enabledContext()));
  EXPECT_EQ(Action::None, reader_touch_policy::classify(100, 300, 100, 340, kWidth, kHeight,
                                                        enabledContext()));
}

TEST(ReaderTouchPolicy, RejectsInvalidDisplayGeometry) {
  EXPECT_EQ(Action::None, reader_touch_policy::classify(0, 0, 0, 100, 0, kHeight, enabledContext()));
  EXPECT_EQ(Action::None, reader_touch_policy::classify(0, 0, 0, 100, kWidth, 0, enabledContext()));
}
}  // namespace
