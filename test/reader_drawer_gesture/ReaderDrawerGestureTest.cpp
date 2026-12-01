#include <gtest/gtest.h>

#include "src/activities/reader/ReaderDrawerGesture.h"

using reader_drawer::Edge;
using reader_drawer::GestureAction;
using reader_drawer::Swipe;

TEST(ReaderDrawerGesture, OpensAndDismissesFromLeftEdge) {
  EXPECT_EQ(GestureAction::Open,
            reader_drawer::classifySwipe(true, true, false, Edge::Left, 480, 180, Swipe{8, 300, 90, 318}));
  EXPECT_EQ(GestureAction::Dismiss,
            reader_drawer::classifySwipe(true, true, true, Edge::Left, 480, 180, Swipe{120, 300, 42, 310}));
}

TEST(ReaderDrawerGesture, OpensAndDismissesFromRightEdge) {
  EXPECT_EQ(GestureAction::Open,
            reader_drawer::classifySwipe(true, true, false, Edge::Right, 480, 180, Swipe{472, 300, 390, 310}));
  EXPECT_EQ(GestureAction::Dismiss,
            reader_drawer::classifySwipe(true, true, true, Edge::Right, 480, 180, Swipe{390, 300, 470, 315}));
}

TEST(ReaderDrawerGesture, RejectsClassicOrDisabledTouch) {
  const Swipe open{8, 300, 90, 310};
  EXPECT_EQ(GestureAction::None,
            reader_drawer::classifySwipe(false, true, false, Edge::Left, 480, 180, open));
  EXPECT_EQ(GestureAction::None,
            reader_drawer::classifySwipe(true, false, false, Edge::Left, 480, 180, open));
}

TEST(ReaderDrawerGesture, RejectsShortDiagonalAndInvalidGeometry) {
  EXPECT_EQ(GestureAction::None, reader_drawer::classifySwipe(true, true, false, Edge::Left, 480, 180,
                                                               Swipe{8, 100, 50, 180}));
  EXPECT_EQ(GestureAction::None, reader_drawer::classifySwipe(true, true, false, Edge::Left, 480, 180,
                                                               Swipe{8, 100, 50, 100}));
  EXPECT_EQ(GestureAction::None, reader_drawer::classifySwipe(true, true, false, Edge::Left, 480, 500,
                                                               Swipe{8, 100, 100, 100}));
}
