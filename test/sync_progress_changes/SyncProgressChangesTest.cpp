#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ProgressChangeFeed.h"

namespace {
static_assert(sizeof(KOReaderProgressChangeView) <= 256, "change views must stay stack/heap bounded");

struct CapturedChange {
  std::string document;
  std::vector<std::string> aliases;
  std::string progress;
  std::string device;
  float percentage = 0;
  int64_t timestamp = 0;
  bool hasPosition = false;
  uint32_t pctQ = 0;
  uint16_t spine = 0;
  uint16_t page = 0;
  uint16_t pages = 1;
  uint16_t paragraph = 0;
  std::string xpath;
};

struct Capture {
  std::vector<CapturedChange> changes;
  bool accept = true;
};

bool capture(const KOReaderProgressChangeView& view, void* context) {
  auto& result = *static_cast<Capture*>(context);
  if (!result.accept) return false;
  CapturedChange change;
  change.document.assign(view.document.data(), view.document.size());
  for (uint8_t i = 0; i < view.aliasCount; ++i)
    change.aliases.emplace_back(view.aliases[i].data(), view.aliases[i].size());
  change.progress.assign(view.progress.data(), view.progress.size());
  change.device.assign(view.device.data(), view.device.size());
  change.percentage = view.percentage;
  change.timestamp = view.timestamp;
  if (view.position) {
    change.hasPosition = true;
    change.pctQ = view.position->pctQ;
    change.spine = view.position->spineIndex;
    change.page = view.position->pageNumber;
    change.pages = view.position->totalPages;
    change.paragraph = view.position->paragraphIndex.value_or(0);
    change.xpath.assign(view.position->xpath.data(), view.position->xpath.size());
  }
  result.changes.push_back(std::move(change));
  return true;
}

constexpr char VALID_PAGE[] = R"({"cursor":4812,"more":false,"changes":[
  {"document":"0123456789abcdef0123456789abcdef","aliases":["ffeeddccbbaa99887766554433221100"],
   "percentage":0.4213,"progress":"/body/DocFragment[12]/body/p[3]/text().0",
   "position":{"pctQ":421300,"spine":12,"page":3,"pages":31,"para":8,"li":2,"anchor":"ch12","xpath":"/body/DocFragment[12]/body/p[3]"},
   "device":"Phone","device_id":"phone","timestamp":1791234567},
  {"document":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","aliases":[],"percentage":0,
   "progress":"/body/p[1]","position":null,"device":"Reader","timestamp":1791234570}
]})";
}  // namespace

TEST(SyncProgressChanges, ParsesOneBoundedPageAndPreservesSupportedPositionFields) {
  char json[sizeof(VALID_PAGE)];
  std::copy(std::begin(VALID_PAGE), std::end(VALID_PAGE), json);
  Capture captured;
  KOReaderProgressChangesPage page{99, true, 99};

  EXPECT_EQ(KOReaderProgressChangeFeed::parse(json, sizeof(VALID_PAGE) - 1, 4800, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::OK);
  EXPECT_EQ(page.cursor, 4812u);
  EXPECT_FALSE(page.more);
  EXPECT_EQ(page.count, 2);
  ASSERT_EQ(captured.changes.size(), 2u);
  const auto& first = captured.changes.front();
  EXPECT_EQ(first.document, "0123456789abcdef0123456789abcdef");
  ASSERT_EQ(first.aliases.size(), 1u);
  EXPECT_EQ(first.aliases[0], "ffeeddccbbaa99887766554433221100");
  EXPECT_EQ(first.device, "Phone");
  EXPECT_EQ(first.timestamp, 1791234567);
  EXPECT_NEAR(first.percentage, 0.4213f, 0.0001f);
  ASSERT_TRUE(first.hasPosition);
  EXPECT_EQ(first.pctQ, 421300u);
  EXPECT_EQ(first.spine, 12);
  EXPECT_EQ(first.page, 3);
  EXPECT_EQ(first.pages, 31);
  EXPECT_EQ(first.paragraph, 8);
  EXPECT_EQ(first.xpath, "/body/DocFragment[12]/body/p[3]");
  EXPECT_FALSE(captured.changes.back().hasPosition);
}

TEST(SyncProgressChanges, AcceptsAnEmptyCurrentPage) {
  char json[] = R"({"cursor":7,"more":false,"changes":[]})";
  Capture captured;
  KOReaderProgressChangesPage page;
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(json, sizeof(json) - 1, 7, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::OK);
  EXPECT_EQ(page.cursor, 7u);
  EXPECT_EQ(page.count, 0);
}

TEST(SyncProgressChanges, ValidatesWholePageBeforeCallingVisitor) {
  char json[] = R"({"cursor":10,"more":false,"changes":[
    {"document":"0123456789abcdef0123456789abcdef","percentage":0.5,"progress":"/body/p[1]","device":"A","timestamp":1},
    {"document":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","percentage":1.5,"progress":"/body/p[2]","device":"B","timestamp":2}
  ]})";
  Capture captured;
  KOReaderProgressChangesPage page{77, true, 9};
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(json, sizeof(json) - 1, 0, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::INVALID_SCHEMA);
  EXPECT_TRUE(captured.changes.empty());
  EXPECT_EQ(page.cursor, 77u);
  EXPECT_TRUE(page.more);
  EXPECT_EQ(page.count, 9);
}

TEST(SyncProgressChanges, RejectsBackwardsCursorsAndMalformedJson) {
  char backwards[] = R"({"cursor":4,"more":false,"changes":[]})";
  char malformed[] = R"({"cursor":4,"more":false,"changes":[)";
  Capture captured;
  KOReaderProgressChangesPage page;
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(backwards, sizeof(backwards) - 1, 5, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::INVALID_SCHEMA);
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(malformed, sizeof(malformed) - 1, 0, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::INVALID_JSON);
}

TEST(SyncProgressChanges, VisitorStopDoesNotCommitCursor) {
  char json[] = R"({"cursor":88,"more":false,"changes":[
    {"document":"0123456789abcdef0123456789abcdef","percentage":0.5,"progress":"/body/p[1]","device":"A","timestamp":1}
  ]})";
  Capture captured;
  captured.accept = false;
  KOReaderProgressChangesPage page{55, true, 3};
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(json, sizeof(json) - 1, 50, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::VISITOR_STOPPED);
  EXPECT_EQ(page.cursor, 55u);
  EXPECT_TRUE(page.more);
  EXPECT_EQ(page.count, 3);
}

TEST(SyncProgressChanges, RejectsOversizedPagesStringsAndAliasLists) {
  std::string oversized(KOReaderProgressChangeFeed::MAX_RESPONSE_BYTES + 1, ' ');
  Capture captured;
  KOReaderProgressChangesPage page;
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(oversized.data(), oversized.size(), 0, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::INVALID_SCHEMA);

  std::string tooManyAliases = R"({"cursor":1,"more":false,"changes":[{"document":"0123456789abcdef0123456789abcdef","aliases":[)";
  for (uint8_t i = 0; i <= KOReaderProgressChange::MAX_ALIASES; ++i) {
    if (i) tooManyAliases += ',';
    char id[33];
    std::snprintf(id, sizeof(id), "%032x", static_cast<unsigned>(i + 1));
    tooManyAliases += '"';
    tooManyAliases += id;
    tooManyAliases += '"';
  }
  tooManyAliases += R"(],"percentage":0.5,"progress":"/body/p[1]","device":"A","timestamp":1}]})";
  EXPECT_EQ(KOReaderProgressChangeFeed::parse(tooManyAliases.data(), tooManyAliases.size(), 0, capture, &captured, page),
            KOReaderProgressChangeFeed::ParseResult::INVALID_SCHEMA);
}
