#include <gtest/gtest.h>
#include <openssl/evp.h>

#include "HalStorage.h"
#include "NearbyVerifiedReceive.h"

namespace {
using namespace NearbyVerifiedReceive;

TEST(NearbyVerifiedReceiveTest, ConfinesAndChecksBeforePublishing) {
  Storage.reset();
  Artifact artifact{"Example.epub", 6, {}};
  const std::string data = "sample";
  ASSERT_EQ(EVP_Digest(data.data(), data.size(), artifact.sha256.data(), nullptr, EVP_sha256(), nullptr), 1);
  const auto download = [&](const SyncV1Outbox::WriteResponse& write) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(data.data());
    return write(bytes, 2) && write(bytes + 2, 4);
  };
  EXPECT_EQ(receive("/../system", artifact, download), Result::Invalid);
  auto bad = artifact;
  bad.sha256[0] ^= 1;
  EXPECT_EQ(receive("/books", bad, download), Result::DigestMismatch);
  EXPECT_FALSE(Storage.exists("/books/Example.epub.https.part"));
  EXPECT_FALSE(Storage.exists("/books/Example.epub"));
  bad = artifact;
  bad.bytes--;
  EXPECT_EQ(receive("/books", bad, download), Result::TransferFailed);
  bool cancel = true;
  EXPECT_EQ(receive("/books", artifact, download, &cancel), Result::Canceled);
  EXPECT_EQ(receiveFromRelay({}, "book-id", "/books", artifact), Result::Invalid);
  ASSERT_EQ(receive("/books", artifact, download), Result::Ok);
  ASSERT_TRUE(Storage.bytes("/books/Example.epub"));
  const auto& installed = *Storage.bytes("/books/Example.epub");
  EXPECT_EQ(std::string(installed.begin(), installed.end()), data);
  EXPECT_EQ(receive("/books", artifact, download), Result::Ok);
  const std::string replacementData = "replacement";
  Artifact replacement{"Example.epub", replacementData.size(), {}};
  ASSERT_EQ(EVP_Digest(replacementData.data(), replacementData.size(), replacement.sha256.data(), nullptr, EVP_sha256(),
                       nullptr),
            1);
  const auto replacementFetch = [&](const SyncV1Outbox::WriteResponse& write) {
    return write(reinterpret_cast<const uint8_t*>(replacementData.data()), replacementData.size());
  };
  EXPECT_EQ(receive("/books", replacement, replacementFetch), Result::Exists);
  EXPECT_EQ(receive("/books", replacement, replacementFetch, nullptr, true), Result::Ok);
  ASSERT_TRUE(Storage.bytes("/books/Example.epub"));
  EXPECT_EQ(std::string(Storage.bytes("/books/Example.epub")->begin(), Storage.bytes("/books/Example.epub")->end()),
            replacementData);
  EXPECT_FALSE(Storage.exists("/books/Example.epub.https.bak"));
}

TEST(NearbyVerifiedReceiveTest, FailedReplacementRestoresOriginalAndRetryRecognizesPublishedDigest) {
  Storage.reset();
  const std::string original = "original";
  Artifact oldArtifact{"Example.txt", original.size(), {}};
  ASSERT_EQ(EVP_Digest(original.data(), original.size(), oldArtifact.sha256.data(), nullptr, EVP_sha256(), nullptr), 1);
  auto sendBytes = [](const std::string& bytes) {
    return [bytes](const SyncV1Outbox::WriteResponse& write) {
      return write(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
    };
  };
  ASSERT_EQ(receive("/books", oldArtifact, sendBytes(original)), Result::Ok);
  const std::string replacement = "new version";
  Artifact next{"Example.txt", replacement.size(), {}};
  ASSERT_EQ(EVP_Digest(replacement.data(), replacement.size(), next.sha256.data(), nullptr, EVP_sha256(), nullptr), 1);
  Storage.failNextRenameFrom("/books/Example.txt.https.part");
  EXPECT_EQ(receive("/books", next, sendBytes(replacement), nullptr, true), Result::StorageError);
  ASSERT_TRUE(Storage.bytes("/books/Example.txt"));
  EXPECT_EQ(std::string(Storage.bytes("/books/Example.txt")->begin(), Storage.bytes("/books/Example.txt")->end()),
            original);
  EXPECT_FALSE(Storage.exists("/books/Example.txt.https.bak"));
  EXPECT_EQ(receive("/books", next, sendBytes(replacement), nullptr, true), Result::Ok);
  EXPECT_EQ(receive("/books", next, sendBytes(replacement), nullptr, true), Result::Ok);
}

TEST(NearbyVerifiedReceiveTest, ReplacementRecoveryRequiresOurVerifiedStageAndPreservesUnrelatedBackup) {
  Storage.reset();
  auto writeFile = [](const char* path, const std::string& bytes) {
    HalFile file;
    EXPECT_TRUE(Storage.openFileForWrite("TEST", path, file));
    EXPECT_EQ(file.write(bytes.data(), bytes.size()), bytes.size());
    EXPECT_TRUE(file.sync());
    EXPECT_TRUE(file.close());
  };
  const std::string old = "old bytes", replacement = "new bytes";
  Artifact next{"Example.epub", replacement.size(), {}};
  ASSERT_EQ(EVP_Digest(replacement.data(), replacement.size(), next.sha256.data(), nullptr, EVP_sha256(), nullptr), 1);
  writeFile("/books/Example.epub", old);
  ASSERT_TRUE(Storage.rename("/books/Example.epub", "/books/Example.epub.https.bak"));
  writeFile("/books/Example.epub.https.part", replacement);
  constexpr char hex[] = "0123456789abcdef";
  std::string transaction = std::to_string(replacement.size()) + "\n";
  for (const uint8_t byte : next.sha256) {
    transaction.push_back(hex[byte >> 4]);
    transaction.push_back(hex[byte & 0x0f]);
  }
  writeFile("/books/Example.epub.https.txn", transaction);
  const auto fetch = [&](const SyncV1Outbox::WriteResponse& write) {
    return write(reinterpret_cast<const uint8_t*>(replacement.data()), replacement.size());
  };
  EXPECT_EQ(receive("/books", next, fetch, nullptr, true), Result::Ok);
  ASSERT_TRUE(Storage.bytes("/books/Example.epub"));
  EXPECT_EQ(std::string(Storage.bytes("/books/Example.epub")->begin(), Storage.bytes("/books/Example.epub")->end()),
            replacement);
  EXPECT_FALSE(Storage.exists("/books/Example.epub.https.bak"));

  Storage.reset();
  writeFile("/books/Example.epub", old);
  writeFile("/books/Example.epub.https.txn", "1\n" + std::string(64, '0'));
  EXPECT_EQ(receive("/books", next, fetch, nullptr, true), Result::Ok);
  ASSERT_TRUE(Storage.bytes("/books/Example.epub"));
  EXPECT_EQ(std::string(Storage.bytes("/books/Example.epub")->begin(), Storage.bytes("/books/Example.epub")->end()),
            replacement);
  EXPECT_FALSE(Storage.exists("/books/Example.epub.https.txn"));

  Storage.reset();
  writeFile("/books/Example.epub.https.bak", "unrelated");
  EXPECT_EQ(receive("/books", next, fetch, nullptr, true), Result::StorageError);
  EXPECT_TRUE(Storage.bytes("/books/Example.epub.https.bak"));
  EXPECT_FALSE(Storage.exists("/books/Example.epub"));
}
}  // namespace

TEST(NearbyVerifiedReceiveTest, UploadSuppliesExactFileSizeAndDigest) {
  using namespace NearbyVerifiedReceive;
  Storage.reset();
  HalFile book;
  ASSERT_TRUE(Storage.openFileForWrite("TEST", "/books/Example.epub", book));
  ASSERT_EQ(book.write("abc", 3), 3u);
  ASSERT_TRUE(book.close());
  const auto upload = [](size_t size, std::string_view hash, const SyncV1Outbox::ReadBody& read) {
    EXPECT_EQ(size, 3u);
    EXPECT_EQ(hash, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    uint8_t bytes[3]{};
    EXPECT_TRUE(read(bytes, sizeof(bytes)));
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(bytes), sizeof(bytes)), "abc");
    return true;
  };
  EXPECT_EQ(send("/books", "Example.epub", upload), Result::Ok);
  EXPECT_EQ(send("/books", "../Example.epub", upload), Result::Invalid);
  EXPECT_EQ(sendToRelay({}, "known-offer", "/books", "Example.epub"), Result::Invalid);
}
