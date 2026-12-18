#include <gtest/gtest.h>
#include <openssl/evp.h>

#include <algorithm>
#include <cstring>

#include "HalStorage.h"
#include "SyncV1Outbox.h"

namespace {
using namespace SyncV1Outbox;
constexpr char kPath[] = "/.crosspoint/v1-outbox";
constexpr char kDevice[] = "test-device";
constexpr Identity kIdentity{kDevice, "https://relay.example/pair-account"};

std::string digest(std::string_view body) {
  uint8_t hash[32]{};
  EXPECT_EQ(EVP_Digest(body.data(), body.size(), hash, nullptr, EVP_sha256(), nullptr), 1);
  std::string text;
  for (uint8_t byte : hash) {
    text += "0123456789abcdef"[byte >> 4];
    text += "0123456789abcdef"[byte & 15];
  }
  return text;
}

std::string readExact(size_t size, const ReadBody& read) {
  std::string body(size, '\0');
  for (size_t offset = 0; offset < size; offset += 7) {
    if (!read(reinterpret_cast<uint8_t*>(body.data() + offset), std::min<size_t>(7, size - offset))) return {};
  }
  return body;
}

std::string reply(std::string_view body) {
  return R"({"schema":"nooir.sync.ack.v1","requestId":"01000000000000000000000000000000","requestSha256":")" +
         digest(body) +
         R"(","cursor":"12","results":[)"
         R"({"operationId":"02000000000000000000000000000000","status":"applied","entityRevision":"8"},)"
         R"({"operationId":"03000000000000000000000000000000","status":"conflict","entityRevision":"11",)"
         R"("code":"stale_base","current":{"note":"remote"}},)"
         R"({"operationId":"04000000000000000000000000000000","status":"replayed","entityRevision":"2"},)"
         R"({"operationId":"05000000000000000000000000000000","status":"applied","entityRevision":"1"}]})";
}

bool emit(const WriteResponse& out, const std::string& response) {
  return out(reinterpret_cast<const uint8_t*>(response.data()), response.size());
}

class SyncV1OutboxTest : public testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    batch.requestId[0] = 1;
    std::strcpy(batch.deviceId, kDevice);
    batch.deviceIdLength = sizeof(kDevice) - 1;
    batch.sinceCursor = 9;
    batch.changeCount = 4;
    for (size_t i = 0; i < batch.changeCount; ++i) {
      auto& change = batch.changes[i];
      change.operationId[0] = static_cast<uint8_t>(i + 2);
      change.entity = static_cast<EntityKind>(i + 1);
      std::strcpy(change.entityId, "book:one");
      change.entityIdLength = 8;
      change.baseRevision = i;
    }
    batch.changes[2].mutation = Mutation::Tombstone;
    batch.changes[3].mutation = Mutation::Append;
  }

  Result prepare() {
    return journal.prepare(kIdentity, batch, [](size_t index) -> std::string_view {
      constexpr const char* bodies[] = {R"({"page":14})", R"({"note":"local"})", "{}", R"({"seconds":33})"};
      return bodies[index];
    });
  }
  Journal journal{kPath};
  Batch batch{};
};

TEST_F(SyncV1OutboxTest, RetriesIdenticalBytesAndPersistsMixedResultsBeforeRetirement) {
  ASSERT_EQ(prepare(), Result::Ready);
  EXPECT_EQ(prepare(), Result::Pending);
  std::string sent;
  EXPECT_EQ(journal.exchange(kIdentity,
                             [&](size_t size, const ReadBody& read, const WriteResponse&) {
                               sent = readExact(size, read);
                               return false;
                             }),
            Result::NetworkError);
  ASSERT_FALSE(sent.empty());
  EXPECT_NE(sent.find(R"("payloadSha256":")" + digest(R"({"page":14})")), std::string::npos);
  EXPECT_NE(sent.find(R"("entity":"folder","mutation":"tombstone")"), std::string::npos);

  Journal restarted(kPath);
  auto exchange = [&](size_t size, const ReadBody& read, const WriteResponse& out) {
    EXPECT_EQ(readExact(size, read), sent);
    return emit(out, reply(sent));
  };
  EXPECT_EQ(restarted.exchange({"other-device", kIdentity.audience}, exchange), Result::Invalid);
  EXPECT_EQ(restarted.exchange({kDevice, "https://other-relay.example/pair-account"}, exchange), Result::Invalid);
  Storage.failNextRenameFrom(std::string(kPath) + ".tmp");
  EXPECT_EQ(restarted.exchange(kIdentity, exchange), Result::StorageError);
  ASSERT_EQ(restarted.exchange(kIdentity, exchange), Result::Recorded);
  EXPECT_EQ(restarted.exchange(kIdentity,
                               [](size_t, const ReadBody&, const WriteResponse&) {
                                 ADD_FAILURE() << "Already recorded";
                                 return false;
                               }),
            Result::Recorded);

  Batch restored;
  BatchAck ack;
  std::string response;
  ASSERT_EQ(restarted.results(kIdentity, restored, ack, response), Result::Recorded);
  EXPECT_EQ(ack.acknowledgements[1].result, Ack::Conflict);
  EXPECT_EQ(response, reply(sent));
  std::string preserved;
  EXPECT_EQ(restarted.readRequest(kIdentity,
                                  [&](const uint8_t* data, size_t bytes) {
                                    preserved.append(reinterpret_cast<const char*>(data), bytes);
                                    return true;
                                  }),
            Result::Ready);
  EXPECT_EQ(preserved, sent);
  EXPECT_EQ(restarted.retire(kIdentity, ack), Result::Empty);
  EXPECT_EQ(restarted.results(kIdentity, restored, ack, response), Result::Empty);
}

TEST_F(SyncV1OutboxTest, RefusesMismatchedAckAndMalformedPayload) {
  EXPECT_EQ(journal.prepare(kIdentity, batch, [](size_t) { return "{},{}"; }), Result::Invalid);
  ASSERT_EQ(prepare(), Result::Ready);
  EXPECT_EQ(journal.exchange(kIdentity,
                             [&](size_t size, const ReadBody& read, const WriteResponse& out) {
                               const auto sent = readExact(size, read);
                               return emit(out, reply(sent + " "));
                             }),
            Result::Invalid);
  BatchAck ack;
  std::string body;
  EXPECT_EQ(journal.results(kIdentity, batch, ack, body), Result::Pending);
}
}  // namespace
