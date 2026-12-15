#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#include "AuthenticatedCatalog.h"

namespace {
using namespace AssetCatalog;

std::string fixtureText(const char* name) {
  std::ifstream input(std::string(ASSET_SIGNING_FIXTURE_DIR) + "/" + name, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(input), {});
}

std::vector<uint8_t> fixtureBytes(const char* name) {
  const auto content = fixtureText(name);
  return {content.begin(), content.end()};
}

TEST(AuthenticatedAssetCatalog, VerifiesExactBytesAndHidesUntrustedParseState) {
  auto payload = fixtureText("catalog.json");
  auto key = fixtureBytes("public-key.der");
  auto signature = fixtureBytes("signature.der");
  const auto keyId = fixtureText("key-id.txt");
  ASSERT_EQ(keyId.size(), SIGNING_KEY_ID_HEX_BYTES);
  TrustAnchor anchor{keyId.c_str(), key.data(), key.size()};
  Options options;
  AuthenticatedParser parser(options);
  ASSERT_EQ(parser.begin(anchor, 1, 0, signature.data(), signature.size()), AuthenticationResult::READY);
  for (size_t offset = 0; offset < payload.size(); offset += 17) {
    const size_t count = std::min<size_t>(17, payload.size() - offset);
    ASSERT_TRUE(parser.feed(payload.data() + offset, count));
    EXPECT_EQ(parser.catalog(), nullptr);
  }
  ASSERT_EQ(parser.finish(), AuthenticationResult::OK);
  ASSERT_NE(parser.catalog(), nullptr);
  ASSERT_EQ(parser.catalog()->count, 1u);
  EXPECT_STREQ(parser.catalog()->entries[0].code, "fi");
}

TEST(AuthenticatedAssetCatalog, RejectsRollbackWrongKeyAndTampering) {
  auto payload = fixtureText("catalog.json");
  auto key = fixtureBytes("public-key.der");
  auto signature = fixtureBytes("signature.der");
  const auto keyId = fixtureText("key-id.txt");
  TrustAnchor anchor{keyId.c_str(), key.data(), key.size()};

  AuthenticatedParser rollback({});
  EXPECT_EQ(rollback.begin(anchor, 1, 1, signature.data(), signature.size()), AuthenticationResult::SEQUENCE_ROLLBACK);

  const std::string wrongId(64, '0');
  TrustAnchor wrongAnchor{wrongId.c_str(), key.data(), key.size()};
  AuthenticatedParser wrongKey({});
  EXPECT_EQ(wrongKey.begin(wrongAnchor, 2, 1, signature.data(), signature.size()),
            AuthenticationResult::KEY_ID_MISMATCH);

  AuthenticatedParser tampered({});
  ASSERT_EQ(tampered.begin(anchor, 2, 1, signature.data(), signature.size()), AuthenticationResult::READY);
  const auto revision = payload.find("7a81bdf8");
  ASSERT_NE(revision, std::string::npos);
  payload[revision] = '8';
  ASSERT_TRUE(tampered.feed(payload.data(), payload.size()));
  EXPECT_EQ(tampered.finish(), AuthenticationResult::INVALID_SIGNATURE);
  EXPECT_EQ(tampered.catalog(), nullptr);

  signature[signature.size() / 2] ^= 0x01;
  AuthenticatedParser badSignature({});
  const auto original = fixtureText("catalog.json");
  ASSERT_EQ(badSignature.begin(anchor, 2, 1, signature.data(), signature.size()), AuthenticationResult::READY);
  ASSERT_TRUE(badSignature.feed(original.data(), original.size()));
  EXPECT_EQ(badSignature.finish(), AuthenticationResult::INVALID_SIGNATURE);
}

TEST(AuthenticatedAssetCatalog, FingerprintMatchesCanonicalSpkiDer) {
  const auto key = fixtureBytes("public-key.der");
  char actual[65]{};
  ASSERT_TRUE(fingerprint(key.data(), key.size(), actual));
  EXPECT_EQ(std::string(actual), fixtureText("key-id.txt").substr(0, 64));
  EXPECT_FALSE(fingerprint(nullptr, key.size(), actual));
  EXPECT_FALSE(fingerprint(key.data(), 0, actual));
}
}  // namespace
