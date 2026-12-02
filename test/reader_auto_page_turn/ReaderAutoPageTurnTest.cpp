#include <gtest/gtest.h>

#include "activities/reader/ReaderAutoPageTurn.h"

TEST(ReaderAutoPageTurn, UsesExpectedBoundedRateOptions) {
  EXPECT_EQ(reader_auto_page_turn::OPTION_COUNT, 5);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(0), 0);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(1), 1);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(2), 3);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(3), 6);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(4), 12);
  EXPECT_EQ(reader_auto_page_turn::pagesPerMinute(255), 12);
}

TEST(ReaderAutoPageTurn, ProducesBoundedIntervalsAndCanBeDisabled) {
  EXPECT_EQ(reader_auto_page_turn::intervalMs(0), 0U);
  EXPECT_EQ(reader_auto_page_turn::intervalMs(1), 60000U);
  EXPECT_EQ(reader_auto_page_turn::intervalMs(2), 20000U);
  EXPECT_EQ(reader_auto_page_turn::intervalMs(3), 10000U);
  EXPECT_EQ(reader_auto_page_turn::intervalMs(4), 5000U);
  EXPECT_EQ(reader_auto_page_turn::intervalMs(255), 5000U);
  EXPECT_EQ(reader_auto_page_turn::nextDeadline(1000, 0), 0U);
  EXPECT_EQ(reader_auto_page_turn::nextDeadline(1000, 1), 61000U);
  EXPECT_EQ(reader_auto_page_turn::nextDeadline(0xfffffff0U, 1), 59984U);
  EXPECT_EQ(reader_auto_page_turn::nextDeadline(0xffff15a0U, 1), 1U);
}

TEST(ReaderAutoPageTurn, DeadlineComparisonHandlesMillisWraparound) {
  EXPECT_FALSE(reader_auto_page_turn::deadlineReached(1999, 2000));
  EXPECT_TRUE(reader_auto_page_turn::deadlineReached(2000, 2000));
  EXPECT_TRUE(reader_auto_page_turn::deadlineReached(0x10U, 0xfffffff0U));
  EXPECT_FALSE(reader_auto_page_turn::deadlineReached(0x10U, 0));
}

TEST(ReaderAutoPageTurn, LogicalNextPageRespectsDirectionAndBounds) {
  EXPECT_FALSE(reader_auto_page_turn::hasLogicalNextPage(0, 0, false));
  EXPECT_TRUE(reader_auto_page_turn::hasLogicalNextPage(0, 4, false));
  EXPECT_TRUE(reader_auto_page_turn::hasLogicalNextPage(2, 4, false));
  EXPECT_FALSE(reader_auto_page_turn::hasLogicalNextPage(3, 4, false));
  EXPECT_FALSE(reader_auto_page_turn::hasLogicalNextPage(0, 4, true));
  EXPECT_TRUE(reader_auto_page_turn::hasLogicalNextPage(3, 4, true));
  EXPECT_FALSE(reader_auto_page_turn::hasLogicalNextPage(4, 4, true));
}
