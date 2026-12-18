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
  EXPECT_EQ(receive("/books", artifact, download), Result::Exists);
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
