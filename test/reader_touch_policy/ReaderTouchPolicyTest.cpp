#include "util/ReaderTouchGesturePolicy.h"
#include "util/PiccoFunctionSwitchPolicy.h"
#include "util/ReaderTouchTransitionGate.h"
#include "util/ReaderTouchTransitionGate.h"

#include <gtest/gtest.h>

using ReaderTouchGesturePolicy::Action;

TEST(ReaderTouchGesturePolicy, RoutesCenterSwipesAndKeepsLegacyEdgesReserved) {
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 360, 240, 620, 480,
                                               800));
  EXPECT_EQ(Action::ReaderMenu,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 620, 240, 360, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 20, 240, 300, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 780, 240, 500, 480,
                                               800));
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, false, true, true, 240, 20, 240, 300, 480,
                                               800));
}

TEST(ReaderTouchGesturePolicy, RespectsDeviceLockOverlayAndPhysicalInputPriority) {
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(false, true, false, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, false, false, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, true, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, true, true, true, true, 240, 300, 240, 600, 480,
                                               800));
}

TEST(ReaderTouchGesturePolicy, ShortHorizontalAndDisabledGesturesDoNothing) {
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, false, true, 240, 300, 240, 350, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, false, 240, 600, 240, 300, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 100, 360, 400, 360, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 360, 240, 400, 480,
                                               800));
}

TEST(ReaderTouchGesturePolicy, NormalizedLogicalCoordinatesWorkInLandscape) {
  // These are already renderer-normalized logical coordinates for a landscape view.
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 180, 240, 400, 800,
                                               480));
  EXPECT_EQ(Action::ReaderMenu,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 400, 240, 180, 800,
                                               480));
}

TEST(PiccoFunctionSwitchPolicy, GPIO6TouchAssignmentTogglesLockBothWays) {
  constexpr uint8_t kOn = 1;
  constexpr uint8_t kOff = 0;
  EXPECT_EQ(kOff, PiccoFunctionSwitchPolicy::toggleTouchControls(kOn, kOn, kOff));
  EXPECT_EQ(kOn, PiccoFunctionSwitchPolicy::toggleTouchControls(kOff, kOn, kOff));
  EXPECT_EQ(kOn, PiccoFunctionSwitchPolicy::toggleTouchControls(99, kOn, kOff));
}

TEST(ReaderTouchTransitionGate, RequiresNeutralFrameAfterLockChange) {
  ReaderTouchTransitionGate gate;
  EXPECT_TRUE(gate.allowsTouch());
  gate.arm();
  EXPECT_FALSE(gate.allowsTouch());
  gate.update(true);
  EXPECT_FALSE(gate.allowsTouch());
  gate.update(false);
  EXPECT_TRUE(gate.allowsTouch());
}

TEST(ReaderTouchGesturePolicy, CoalescesMatchingDirectionsAndCancelsOpposingInputs) {
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{true, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, false, true, false));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, true}),
            ReaderTouchGesturePolicy::coalescePageTurn(false, true, false, true));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, false, false, true));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, true, false, false));
}


TEST(ReaderTouchTransitionGate, RequiresNeutralFrameAfterReaderAndLockTransitions) {
  ReaderTouchTransitionGate gate;
  EXPECT_TRUE(gate.allowsTouch());
  gate.arm();
  EXPECT_FALSE(gate.allowsTouch());
  gate.update(true);
  EXPECT_FALSE(gate.allowsTouch());
  gate.update(true);
  EXPECT_FALSE(gate.allowsTouch());
  gate.update(false);
  EXPECT_TRUE(gate.allowsTouch());
}
