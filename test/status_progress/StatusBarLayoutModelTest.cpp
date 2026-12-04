#include "util/StatusBarLayoutModel.h"

#include <gtest/gtest.h>

using namespace status_bar_layout_model;

TEST(StatusBarLayoutModel, EncodesOrderedFieldsInAllSixSlots) {
  Layout layout{};
  ASSERT_TRUE(toggleField(layout, Slot::TopLeft, Field::Battery));
  ASSERT_TRUE(toggleField(layout, Slot::TopLeft, Field::Clock));
  ASSERT_TRUE(toggleField(layout, Slot::TopCenter, Field::Title));
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::PageCount));
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::ProgressPercent));
  ASSERT_TRUE(toggleField(layout, Slot::BottomLeft, Field::Clock));
  ASSERT_TRUE(toggleField(layout, Slot::BottomCenter, Field::Title));
  ASSERT_TRUE(toggleField(layout, Slot::BottomRight, Field::ProgressPercent));

  EXPECT_EQ(fieldsFor(layout, Slot::TopLeft).fields[0], Field::Battery);
  EXPECT_EQ(fieldsFor(layout, Slot::TopLeft).fields[1], Field::Clock);
  EXPECT_TRUE(contains(layout, Slot::BottomRight, Field::ProgressPercent));
  EXPECT_TRUE(edgeHasFields(layout, true));
  EXPECT_TRUE(edgeHasFields(layout, false));

  EXPECT_EQ(fieldsFor(layout, Slot::TopLeft).count, 2u);
  EXPECT_EQ(fieldsFor(layout, Slot::TopCenter).count, 1u);
  EXPECT_EQ(fieldsFor(layout, Slot::TopRight).count, 2u);
  EXPECT_EQ(fieldsFor(layout, Slot::BottomLeft).count, 1u);
  EXPECT_EQ(fieldsFor(layout, Slot::BottomCenter).count, 1u);
  EXPECT_EQ(fieldsFor(layout, Slot::BottomRight).count, 1u);
}

TEST(StatusBarLayoutModel, ToggleRemovesFieldsWithoutChangingRemainingOrder) {
  Layout layout{};
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::PageCount));
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::Clock));
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::ProgressPercent));

  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::Clock));
  const auto list = fieldsFor(layout, Slot::TopRight);
  ASSERT_EQ(list.count, 2);
  EXPECT_EQ(list.fields[0], Field::PageCount);
  EXPECT_EQ(list.fields[1], Field::ProgressPercent);
}

TEST(StatusBarLayoutModel, MovesFieldsAndRejectsInvalidMoves) {
  Layout layout{};
  ASSERT_TRUE(toggleField(layout, Slot::BottomCenter, Field::PageCount));
  ASSERT_TRUE(toggleField(layout, Slot::BottomCenter, Field::Battery));
  ASSERT_TRUE(toggleField(layout, Slot::BottomCenter, Field::Clock));

  EXPECT_TRUE(moveField(layout, Slot::BottomCenter, 2, 0));
  auto list = fieldsFor(layout, Slot::BottomCenter);
  EXPECT_EQ(list.fields[0], Field::Clock);
  EXPECT_EQ(list.fields[1], Field::PageCount);
  EXPECT_EQ(list.fields[2], Field::Battery);
  EXPECT_FALSE(moveField(layout, Slot::BottomCenter, 3, 0));
  EXPECT_FALSE(moveField(layout, Slot::BottomCenter, 0, 0));
}

TEST(StatusBarLayoutModel, AssignmentCompactsAndReordersFields) {
  Layout layout{};
  ASSERT_TRUE(assignFieldOrder(layout, Slot::TopCenter, Field::Title, 1));
  ASSERT_TRUE(assignFieldOrder(layout, Slot::TopCenter, Field::Clock, 2));
  ASSERT_TRUE(assignFieldOrder(layout, Slot::TopCenter, Field::PageCount, 1));

  const auto list = fieldsFor(layout, Slot::TopCenter);
  ASSERT_EQ(list.count, 3);
  EXPECT_EQ(list.fields[0], Field::PageCount);
  EXPECT_EQ(list.fields[1], Field::Title);
  EXPECT_EQ(list.fields[2], Field::Clock);
  EXPECT_EQ(fieldOrder(layout, Slot::TopCenter, Field::Clock), 3);
  EXPECT_EQ(fieldOrder(layout, Slot::TopCenter, Field::ProgressPercent), 0);

  EXPECT_TRUE(assignFieldOrder(layout, Slot::TopCenter, Field::Title, 0));
  EXPECT_EQ(fieldOrder(layout, Slot::TopCenter, Field::Title), 0);
  EXPECT_EQ(fieldOrder(layout, Slot::TopCenter, Field::Clock), 2);
}

TEST(StatusBarLayoutModel, InvalidPersistedValuesFailClosed) {
  EXPECT_EQ(decodeSlot(0x7u).count, 0u);  // impossible field count
  EXPECT_EQ(decodeSlot(0x1u).count, 0u);  // field id zero
  EXPECT_EQ(decodeSlot(0x4Au).count, 0u); // duplicate PageCount

  Layout layout{};
  layout.encodedSlots[static_cast<size_t>(Slot::TopCenter)] = 0x7u;
  EXPECT_FALSE(edgeHasFields(layout, true));
  EXPECT_TRUE(toggleField(layout, Slot::TopCenter, Field::Title));
  EXPECT_TRUE(contains(layout, Slot::TopCenter, Field::Title));
}

TEST(StatusBarLayoutModel, EmptyRowsCanReleaseTheirReservedSpace) {
  Layout layout{};
  EXPECT_FALSE(edgeHasFields(layout, true));
  EXPECT_FALSE(edgeHasFields(layout, false));
  EXPECT_TRUE(toggleField(layout, Slot::TopCenter, Field::Title));
  EXPECT_TRUE(edgeHasFields(layout, true));
  EXPECT_FALSE(edgeHasFields(layout, false));
}

TEST(StatusBarLayoutModel, AssignedFieldsAreScopedToTheirReaderEdge) {
  Layout layout{};
  ASSERT_TRUE(toggleField(layout, Slot::TopLeft, Field::PageCount));
  ASSERT_TRUE(toggleField(layout, Slot::TopRight, Field::Battery));
  ASSERT_TRUE(toggleField(layout, Slot::BottomCenter, Field::Title));
  ASSERT_TRUE(toggleField(layout, Slot::BottomRight, Field::Clock));

  const auto top = assignedFieldsForEdge(layout, true);
  EXPECT_TRUE(top.pageCount);
  EXPECT_FALSE(top.progressPercent);
  EXPECT_FALSE(top.title);
  EXPECT_TRUE(top.battery);
  EXPECT_FALSE(top.clock);
  EXPECT_TRUE(top.any());

  const auto bottom = assignedFieldsForEdge(layout, false);
  EXPECT_FALSE(bottom.pageCount);
  EXPECT_FALSE(bottom.progressPercent);
  EXPECT_TRUE(bottom.title);
  EXPECT_FALSE(bottom.battery);
  EXPECT_TRUE(bottom.clock);
  EXPECT_TRUE(bottom.any());
}
