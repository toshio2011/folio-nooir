#include <ArduinoJson.h>
#include <gtest/gtest.h>
#include <openssl/evp.h>

#include "HalStorage.h"
#include "RecentBooksStore.h"
#include "SyncPending.h"
#include "SyncV1Pending.h"
#include "util/ClipFile.h"

namespace ClipFile {
bool loadPage(const std::string&, size_t offset, size_t, std::vector<ClippingEntry>& clippings,
              std::vector<std::string>& notes, size_t& totalCount) {
  totalCount = 1;
  if (offset == 0) {
    ClippingEntry clipping;
    clipping.text = "quoted";
    clipping.percentage = 0.375f;
    clippings.push_back(clipping);
    notes.push_back("note");
  }
  return true;
}
}  // namespace ClipFile

TEST(SyncV1PendingTest, StagesExistingDirtyBookAndLeavesBitsUntilResultsAreApplied) {
  using namespace SyncV1Outbox;
  Storage.reset();
  constexpr char book[] = "/Library/example.epub";
  ASSERT_TRUE(SyncPending::mark(book, SyncPending::PROGRESS_BIT | SyncPending::CLIPPINGS_BIT));
  ASSERT_TRUE(SyncPending::markFolderMembership(book));
  const Journal journal("/.crosspoint/v1-test");
  const Identity identity{"reader", "https://relay.example/enrolled"};
  uint8_t next = 2;
  const auto revision = [](EntityKind kind, std::string_view, uint64_t& base) {
    base = static_cast<uint8_t>(kind);
    return true;
  };
  ASSERT_EQ(SyncV1Pending::stage(journal, identity, {1}, 0, revision,
                                 [&](auto& id) {
                                   id[0] = next++;
                                   return true;
                                 }),
            Result::Ready);

  std::string bytes;
  ASSERT_EQ(journal.readRequest(identity,
                                [&](const uint8_t* data, size_t count) {
                                  bytes.append(reinterpret_cast<const char*>(data), count);
                                  return true;
                                }),
            Result::Ready);
  JsonDocument json;
  ASSERT_FALSE(deserializeJson(json, bytes));
  auto changes = json["changes"].as<JsonArray>();
  ASSERT_EQ(changes.size(), 3u);
  EXPECT_EQ(changes[0]["payload"]["percent"].as<unsigned>(), 37u);
  EXPECT_EQ(changes[1]["payload"]["items"][0]["progressBasisPoints"].as<unsigned>(), 3750u);
  EXPECT_STREQ(changes[1]["payload"]["items"][0]["note"], "note");
  EXPECT_STREQ(changes[2]["payload"]["folder"], "/Library");
  EXPECT_STREQ(changes[2]["baseRevision"], "3");

  SyncPending::Cursor cursor;
  ASSERT_TRUE(cursor.begin());
  std::string path;
  uint8_t mask = 0;
  ASSERT_EQ(cursor.next(path, mask), SyncPending::Cursor::Step::Entry);
  EXPECT_EQ(mask, SyncPending::PROGRESS_BIT | SyncPending::CLIPPINGS_BIT | SyncPending::FOLDER_BIT);

  cursor.end();

  std::string ackJson;
  JsonDocument ack;
  ack["schema"] = "nooir.sync.ack.v1";
  ack["requestId"] = json["requestId"];
  uint8_t hash[32]{};
  ASSERT_EQ(EVP_Digest(bytes.data(), bytes.size(), hash, nullptr, EVP_sha256(), nullptr), 1);
  std::string digest;
  for (uint8_t byte : hash) {
    digest += "0123456789abcdef"[byte >> 4];
    digest += "0123456789abcdef"[byte & 15];
  }
  ack["requestSha256"] = digest;
  ack["cursor"] = "3";
  for (const auto change : changes) {
    auto outcome = ack["results"].as<JsonArray>();
    if (outcome.isNull()) outcome = ack["results"].to<JsonArray>();
    auto row = outcome.add<JsonObject>();
    row["operationId"] = change["operationId"];
    row["status"] = "applied";
    row["entityRevision"] = "3";
  }
  serializeJson(ack, ackJson);
  ASSERT_EQ(journal.exchange(identity,
                             [&](size_t size, const ReadBody& input, const WriteResponse& output) {
                               std::string sent(size, '\0');
                               return input(reinterpret_cast<uint8_t*>(sent.data()), sent.size()) && sent == bytes &&
                                      output(reinterpret_cast<const uint8_t*>(ackJson.data()), ackJson.size());
                             }),
            Result::Recorded);

  EXPECT_EQ(SyncV1Pending::consume(journal, identity, [](const auto&, const auto&, auto) { return false; }),
            Result::StorageError);
  RECENT_BOOKS.percent = 38;
  EXPECT_EQ(SyncV1Pending::consume(journal, identity,
                                   [&](const auto&, const auto&, auto receipt) { return receipt == ackJson; }),
            Result::Empty);
  ASSERT_TRUE(cursor.begin());
  ASSERT_EQ(cursor.next(path, mask), SyncPending::Cursor::Step::Entry);
  EXPECT_EQ(mask, SyncPending::PROGRESS_BIT);
  RECENT_BOOKS.percent = 37;
}

TEST(SyncV1PendingTest, DeletedBookStagesTombstoneWithOriginalId) {
  using namespace SyncV1Outbox;
  Storage.reset();
  const auto id = SyncV1Pending::bookRemovalIdentity("/Library/deleted.epub");
  ASSERT_EQ(id.size(), 32u);
  ASSERT_TRUE(SyncV1Pending::recordBookRemoval(id));
  const Journal journal("/.crosspoint/tombstone-test");
  const Identity identity{"reader", "https://relay.example/enrolled"};
  const auto revision = [](EntityKind kind, std::string_view, uint64_t& base) {
    EXPECT_EQ(kind, EntityKind::Folder);
    base = 7;
    return true;
  };
  ASSERT_EQ(SyncV1Pending::stage(journal, identity, {1}, 0, revision,
                                 [](auto& operation) {
                                   operation[0] = 2;
                                   return true;
                                 }),
            Result::Ready);
  std::string sent;
  ASSERT_EQ(journal.readRequest(identity,
                                [&](const uint8_t* data, size_t count) {
                                  sent.append(reinterpret_cast<const char*>(data), count);
                                  return true;
                                }),
            Result::Ready);
  JsonDocument json;
  ASSERT_FALSE(deserializeJson(json, sent));
  EXPECT_EQ(json["changes"].size(), 1u);
  EXPECT_EQ(json["changes"][0]["entityId"].as<std::string>(), id);
  EXPECT_STREQ(json["changes"][0]["mutation"], "tombstone");
  EXPECT_EQ(json["changes"][0]["payload"].size(), 0u);
}
