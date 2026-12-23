#include <gtest/gtest.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/x509.h>

#include <algorithm>
#include <array>
#include <cstring>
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

class MemorySequenceBackend final : public SequenceBackend {
 public:
  SequenceRead read(Channel channel, uint8_t slot, uint8_t output[SEQUENCE_RECORD_BYTES]) override {
    auto& record = records[channel == Channel::Stable ? 0 : 1][slot];
    if (!record.present) return SequenceRead::Missing;
    std::copy(record.bytes.begin(), record.bytes.end(), output);
    return SequenceRead::Found;
  }
  bool write(Channel channel, uint8_t slot, const uint8_t input[SEQUENCE_RECORD_BYTES]) override {
    auto& record = records[channel == Channel::Stable ? 0 : 1][slot];
    std::copy(input, input + SEQUENCE_RECORD_BYTES, record.bytes.begin());
    record.present = true;
    return true;
  }

 private:
  struct Cell {
    std::array<uint8_t, SEQUENCE_RECORD_BYTES> bytes{};
    bool present = false;
  };
  std::array<std::array<Cell, 2>, 2> records{};
};

bool publishResult(const Catalog&, void* context) { return *static_cast<bool*>(context); }

struct EphemeralP256Key {
  EVP_PKEY* key = nullptr;
  std::vector<uint8_t> publicDer;
  std::string keyId;

  EphemeralP256Key() {
    EVP_PKEY_CTX* context = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
    if (!context || EVP_PKEY_keygen_init(context) != 1 ||
        EVP_PKEY_CTX_set_ec_paramgen_curve_nid(context, NID_X9_62_prime256v1) != 1 ||
        EVP_PKEY_keygen(context, &key) != 1) {
      EVP_PKEY_CTX_free(context);
      return;
    }
    EVP_PKEY_CTX_free(context);
    const int bytes = i2d_PUBKEY(key, nullptr);
    if (bytes <= 0) return;
    publicDer.resize(static_cast<size_t>(bytes));
    unsigned char* cursor = publicDer.data();
    if (i2d_PUBKEY(key, &cursor) != bytes) return;
    char fingerprintHex[SIGNING_KEY_ID_HEX_BYTES + 1]{};
    if (fingerprint(publicDer.data(), publicDer.size(), fingerprintHex)) keyId = fingerprintHex;
  }

  ~EphemeralP256Key() { EVP_PKEY_free(key); }

  std::vector<uint8_t> sign(const SigningPurpose purpose, const std::string& payload) const {
    static constexpr uint8_t resourceDomain[] = "FOLIO-NOOIR-RESOURCE-CATALOG";
    static constexpr uint8_t firmwareDomain[] = "FOLIO-NOOIR-FIRMWARE-MANIFEST";
    const uint8_t* domain = purpose == SigningPurpose::FirmwareManifest ? firmwareDomain : resourceDomain;
    const size_t domainBytes =
        purpose == SigningPurpose::FirmwareManifest ? sizeof(firmwareDomain) : sizeof(resourceDomain);
    std::vector<uint8_t> message(domain, domain + domainBytes);
    message.push_back(1);
    constexpr uint64_t sequence = 1;
    for (int shift = 56; shift >= 0; shift -= 8) message.push_back(static_cast<uint8_t>(sequence >> shift));
    message.insert(message.end(), keyId.begin(), keyId.end());
    message.insert(message.end(), payload.begin(), payload.end());

    EVP_MD_CTX* signer = EVP_MD_CTX_new();
    size_t signatureBytes = 0;
    if (!signer || EVP_DigestSignInit(signer, nullptr, EVP_sha256(), nullptr, key) != 1 ||
        EVP_DigestSign(signer, nullptr, &signatureBytes, message.data(), message.size()) != 1) {
      EVP_MD_CTX_free(signer);
      return {};
    }
    std::vector<uint8_t> signature(signatureBytes);
    const int ok = EVP_DigestSign(signer, signature.data(), &signatureBytes, message.data(), message.size());
    EVP_MD_CTX_free(signer);
    if (ok != 1) return {};
    signature.resize(signatureBytes);
    return signature;
  }
};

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

TEST(AuthenticatedAssetCatalog, FirmwareManifestPurposeUsesIndependentP256SignatureDomain) {
  EphemeralP256Key testKey;
  ASSERT_NE(testKey.key, nullptr);
  ASSERT_EQ(testKey.publicDer.empty(), false);
  ASSERT_EQ(testKey.keyId.size(), SIGNING_KEY_ID_HEX_BYTES);
  TrustAnchor anchor{testKey.keyId.c_str(), testKey.publicDer.data(), testKey.publicDer.size()};
  const std::string payload = R"({"schemaVersion":1,"product":"folio-nooir","sequence":1})";

  const auto firmwareSignature = testKey.sign(SigningPurpose::FirmwareManifest, payload);
  ASSERT_FALSE(firmwareSignature.empty());
  AuthenticatedParser firmwareVerifier({});
  ASSERT_EQ(firmwareVerifier.beginSignedPayload(anchor, 1, 0, firmwareSignature.data(), firmwareSignature.size(),
                                                SigningPurpose::FirmwareManifest),
            AuthenticationResult::READY);
  for (size_t offset = 0; offset < payload.size(); offset += 7) {
    ASSERT_TRUE(firmwareVerifier.feed(payload.data() + offset, std::min<size_t>(7, payload.size() - offset)));
  }
  EXPECT_EQ(firmwareVerifier.finish(), AuthenticationResult::OK);

  const auto resourceSignature = testKey.sign(SigningPurpose::ResourceCatalog, payload);
  ASSERT_FALSE(resourceSignature.empty());
  AuthenticatedParser crossPurposeVerifier({});
  ASSERT_EQ(crossPurposeVerifier.beginSignedPayload(anchor, 1, 0, resourceSignature.data(), resourceSignature.size(),
                                                    SigningPurpose::FirmwareManifest),
            AuthenticationResult::READY);
  ASSERT_TRUE(crossPurposeVerifier.feed(payload.data(), payload.size()));
  EXPECT_EQ(crossPurposeVerifier.finish(), AuthenticationResult::INVALID_SIGNATURE);

  AuthenticatedParser resourceVerifier({});
  ASSERT_EQ(resourceVerifier.beginSignedPayload(anchor, 1, 0, resourceSignature.data(), resourceSignature.size()),
            AuthenticationResult::READY);
  ASSERT_TRUE(resourceVerifier.feed(payload.data(), payload.size()));
  EXPECT_EQ(resourceVerifier.finish(), AuthenticationResult::OK);

  AuthenticatedParser tamperVerifier({});
  ASSERT_EQ(tamperVerifier.beginSignedPayload(anchor, 1, 0, firmwareSignature.data(), firmwareSignature.size(),
                                              SigningPurpose::FirmwareManifest),
            AuthenticationResult::READY);
  std::string tampered = payload + " ";
  ASSERT_TRUE(tamperVerifier.feed(tampered.data(), tampered.size()));
  EXPECT_EQ(tamperVerifier.finish(), AuthenticationResult::INVALID_SIGNATURE);
}

TEST(AuthenticatedAssetCatalog, VerifiesBoundedAlternateSchemaWithSameTrustAndSequenceServices) {
  const auto payload = fixtureText("catalog.json");
  const auto key = fixtureBytes("public-key.der");
  const auto signature = fixtureBytes("signature.der");
  const auto keyId = fixtureText("key-id.txt");
  TrustAnchor anchor{keyId.c_str(), key.data(), key.size()};

  AuthenticatedParser parser({});
  const AuthenticationResult beginResult = parser.beginSignedPayload(anchor, 1, 0, signature.data(), signature.size());
  ASSERT_EQ(beginResult, AuthenticationResult::READY);
  for (size_t offset = 0; offset < payload.size(); offset += 13) {
    const size_t count = std::min<size_t>(13, payload.size() - offset);
    ASSERT_TRUE(parser.feed(payload.data() + offset, count));
    EXPECT_EQ(parser.catalog(), nullptr);
  }
  ASSERT_EQ(parser.finish(), AuthenticationResult::OK);
  EXPECT_EQ(parser.catalog(), nullptr);
  EXPECT_NE(parser.signedMessageDigest(), nullptr);

  AuthenticatedParser oversized({});
  ASSERT_EQ(oversized.beginSignedPayload(anchor, 1, 0, signature.data(), signature.size()),
            AuthenticationResult::READY);
  std::vector<char> tooLarge(MAX_SIGNED_PAYLOAD_BYTES + 1, 'x');
  EXPECT_FALSE(oversized.feed(tooLarge.data(), tooLarge.size()));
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

TEST(AuthenticatedAssetCatalog, DurableSequenceAdvancesOnlyAfterResourcePublish) {
  const auto payload = fixtureText("catalog.json");
  const auto key = fixtureBytes("public-key.der");
  const auto signature = fixtureBytes("signature.der");
  const auto keyId = fixtureText("key-id.txt");
  TrustAnchor anchor{keyId.c_str(), key.data(), key.size()};
  MemorySequenceBackend backend;
  SequenceStore sequences(backend);
  bool installed = false;

  VerifiedInstallSession failedInstall({}, sequences, Channel::Stable);
  ASSERT_EQ(failedInstall.begin(anchor, 1, signature.data(), signature.size()), AuthenticationResult::READY);
  ASSERT_TRUE(failedInstall.feed(payload.data(), payload.size()));
  ASSERT_EQ(failedInstall.finish(), AuthenticationResult::OK);
  EXPECT_EQ(failedInstall.publishAndCommit(publishResult, &installed), SequenceStatus::InstallFailed);
  uint64_t highest = 99;
  EXPECT_EQ(sequences.load(Channel::Stable, highest), SequenceStatus::Empty);
  EXPECT_EQ(highest, 0u);

  installed = true;
  VerifiedInstallSession successfulInstall({}, sequences, Channel::Stable);
  ASSERT_EQ(successfulInstall.begin(anchor, 1, signature.data(), signature.size()), AuthenticationResult::READY);
  ASSERT_TRUE(successfulInstall.feed(payload.data(), payload.size()));
  ASSERT_EQ(successfulInstall.finish(), AuthenticationResult::OK);
  EXPECT_EQ(successfulInstall.publishAndCommit(publishResult, &installed), SequenceStatus::Ok);
  EXPECT_EQ(sequences.load(Channel::Stable, highest), SequenceStatus::Ok);
  EXPECT_EQ(highest, 1u);

  VerifiedInstallSession replay({}, sequences, Channel::Stable);
  ASSERT_EQ(replay.begin(anchor, 1, signature.data(), signature.size()), AuthenticationResult::READY);
  ASSERT_TRUE(replay.feed(payload.data(), payload.size()));
  ASSERT_EQ(replay.finish(), AuthenticationResult::OK);
  EXPECT_EQ(replay.publishAndCommit(publishResult, &installed), SequenceStatus::Ok);
}
}  // namespace
