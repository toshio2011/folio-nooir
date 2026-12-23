#include "AuthenticatedCatalog.h"

#include <cstring>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/ecp.h>
#include <mbedtls/pk.h>
#else
#include <openssl/core_names.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#endif

namespace AssetCatalog {
namespace {
bool lowerHexKeyId(const char* value) {
  if (!value || std::strlen(value) != SIGNING_KEY_ID_HEX_BYTES) return false;
  for (size_t i = 0; i < SIGNING_KEY_ID_HEX_BYTES; ++i)
    if (!((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  return true;
}

bool updateDigest(
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    mbedtls_sha256_context& context,
#else
    EVP_MD_CTX* context,
#endif
    const uint8_t* bytes, size_t size) {
  if (!bytes && size) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  return mbedtls_sha256_update(&context, bytes, size) == 0;
#else
  return context && EVP_DigestUpdate(context, bytes, size) == 1;
#endif
}

bool beginDigest(
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    mbedtls_sha256_context& context
#else
    EVP_MD_CTX*& context
#endif
) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_sha256_init(&context);
  return mbedtls_sha256_starts(&context, 0) == 0;
#else
  context = EVP_MD_CTX_new();
  return context && EVP_DigestInit_ex(context, EVP_sha256(), nullptr) == 1;
#endif
}

bool finishDigest(
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    mbedtls_sha256_context& context,
#else
    EVP_MD_CTX* context,
#endif
    uint8_t digest[32]) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  return mbedtls_sha256_finish(&context, digest) == 0;
#else
  unsigned int size = 0;
  return context && EVP_DigestFinal_ex(context, digest, &size) == 1 && size == 32;
#endif
}

void hexDigest(const uint8_t digest[32], char output[65]) {
  static constexpr char kHex[] = "0123456789abcdef";
  for (size_t i = 0; i < 32; ++i) {
    output[i * 2] = kHex[digest[i] >> 4];
    output[i * 2 + 1] = kHex[digest[i] & 0x0f];
  }
  output[64] = '\0';
}

}  // namespace

bool fingerprint(const uint8_t* der, const size_t derBytes, char output[65]) {
  if (!der || !derBytes || derBytes > SIGNING_MAX_SPKI_DER_BYTES || !output) return false;
  uint8_t digest[32];
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  if (mbedtls_sha256(der, derBytes, digest, 0) != 0) return false;
#else
  unsigned int written = 0;
  if (EVP_Digest(der, derBytes, digest, &written, EVP_sha256(), nullptr) != 1 || written != sizeof(digest))
    return false;
#endif
  hexDigest(digest, output);
  return true;
}

AuthenticatedParser::AuthenticatedParser(const Options& options) : parser_(catalog_, options) {}

AuthenticatedParser::~AuthenticatedParser() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  if (begun_) mbedtls_sha256_free(&sha_);
#else
  EVP_MD_CTX_free(sha_);
#endif
}

AuthenticationResult AuthenticatedParser::begin(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                const uint64_t highestAcceptedSequence, const uint8_t* signatureDer,
                                                const size_t signatureBytes) {
  return beginForPurpose(trustAnchor, sequence, highestAcceptedSequence, nullptr, signatureDer, signatureBytes,
                         SigningPurpose::ResourceCatalog);
}

AuthenticationResult AuthenticatedParser::begin(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                const uint64_t highestAcceptedSequence,
                                                const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES],
                                                const uint8_t* signatureDer, const size_t signatureBytes) {
  return beginForPurpose(trustAnchor, sequence, highestAcceptedSequence, equalSequenceDigest, signatureDer,
                         signatureBytes, SigningPurpose::ResourceCatalog);
}

AuthenticationResult AuthenticatedParser::beginForPurpose(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                          const uint64_t highestAcceptedSequence,
                                                          const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES],
                                                          const uint8_t* signatureDer, const size_t signatureBytes,
                                                          const SigningPurpose purpose) {
  if (begun_ || !trustAnchor.subjectPublicKeyInfoDer || !trustAnchor.subjectPublicKeyInfoDerBytes ||
      trustAnchor.subjectPublicKeyInfoDerBytes > SIGNING_MAX_SPKI_DER_BYTES || !lowerHexKeyId(trustAnchor.keyId) ||
      !signatureDer || !signatureBytes || signatureBytes > SIGNING_MAX_ECDSA_DER_BYTES)
    return result_ = AuthenticationResult::INVALID_INPUT;
  if (sequence < highestAcceptedSequence ||
      (sequence == highestAcceptedSequence && (!sequence || !equalSequenceDigest)) ||
      (sequence > highestAcceptedSequence && equalSequenceDigest))
    return result_ = AuthenticationResult::SEQUENCE_ROLLBACK;

  char actualKeyId[65];
  if (!fingerprint(trustAnchor.subjectPublicKeyInfoDer, trustAnchor.subjectPublicKeyInfoDerBytes, actualKeyId))
    return result_ = AuthenticationResult::CRYPTO_ERROR;
  if (std::strcmp(actualKeyId, trustAnchor.keyId) != 0) return result_ = AuthenticationResult::KEY_ID_MISMATCH;

  if (!beginDigest(sha_)) return result_ = AuthenticationResult::CRYPTO_ERROR;
  begun_ = true;
  anchor_ = &trustAnchor;
  signature_ = signatureDer;
  signatureBytes_ = signatureBytes;
  sequence_ = sequence;
  expectEqualDigest_ = sequence == highestAcceptedSequence;
  if (expectEqualDigest_) std::memcpy(expectedEqualDigest_, equalSequenceDigest, SEQUENCE_DIGEST_BYTES);

  // Signed bytes: purpose domain including NUL, format version, uint64
  // sequence in big-endian, 64-byte lowercase key ID, then exact wire bytes.
  static constexpr uint8_t kResourceDomain[] = "FOLIO-NOOIR-RESOURCE-CATALOG";
  static constexpr uint8_t kFirmwareDomain[] = "FOLIO-NOOIR-FIRMWARE-MANIFEST";
  if (purpose != SigningPurpose::ResourceCatalog && purpose != SigningPurpose::FirmwareManifest)
    return result_ = AuthenticationResult::INVALID_INPUT;
  const uint8_t* domain = purpose == SigningPurpose::FirmwareManifest ? kFirmwareDomain : kResourceDomain;
  const size_t domainBytes =
      purpose == SigningPurpose::FirmwareManifest ? sizeof(kFirmwareDomain) : sizeof(kResourceDomain);
  const uint8_t formatVersion = 1;
  uint8_t sequenceBytes[8];
  for (size_t i = 0; i < sizeof(sequenceBytes); ++i)
    sequenceBytes[i] = static_cast<uint8_t>(sequence >> ((sizeof(sequenceBytes) - 1 - i) * 8));
  const bool ok = updateDigest(sha_, domain, domainBytes) &&
                  updateDigest(sha_, &formatVersion, sizeof(formatVersion)) &&
                  updateDigest(sha_, sequenceBytes, sizeof(sequenceBytes)) &&
                  updateDigest(sha_, reinterpret_cast<const uint8_t*>(trustAnchor.keyId), SIGNING_KEY_ID_HEX_BYTES);
  if (!ok) return result_ = AuthenticationResult::CRYPTO_ERROR;
  return result_ = AuthenticationResult::READY;
}

AuthenticationResult AuthenticatedParser::beginSignedPayload(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                             const uint64_t highestAcceptedSequence,
                                                             const uint8_t* signatureDer, const size_t signatureBytes) {
  return beginSignedPayload(trustAnchor, sequence, highestAcceptedSequence, nullptr, signatureDer, signatureBytes);
}

AuthenticationResult AuthenticatedParser::beginSignedPayload(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                             const uint64_t highestAcceptedSequence,
                                                             const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES],
                                                             const uint8_t* signatureDer, const size_t signatureBytes) {
  const AuthenticationResult result =
      begin(trustAnchor, sequence, highestAcceptedSequence, equalSequenceDigest, signatureDer, signatureBytes);
  if (result == AuthenticationResult::READY) signedPayloadMode_ = true;
  return result;
}

AuthenticationResult AuthenticatedParser::beginSignedPayload(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                             const uint64_t highestAcceptedSequence,
                                                             const uint8_t* signatureDer, const size_t signatureBytes,
                                                             const SigningPurpose purpose) {
  const AuthenticationResult result =
      beginForPurpose(trustAnchor, sequence, highestAcceptedSequence, nullptr, signatureDer, signatureBytes, purpose);
  if (result == AuthenticationResult::READY) signedPayloadMode_ = true;
  return result;
}

bool AuthenticatedParser::feed(const char* bytes, const size_t size) {
  if (!begun_ || result_ != AuthenticationResult::READY ||
      (signedPayloadMode_ && size > MAX_SIGNED_PAYLOAD_BYTES - payloadBytes_) ||
      (!signedPayloadMode_ && !parser_.feed(bytes, size)) ||
      !updateDigest(sha_, reinterpret_cast<const uint8_t*>(bytes), size)) {
    result_ = AuthenticationResult::INVALID_CATALOG;
    catalog_.count = 0;
    return false;
  }
  payloadBytes_ += size;
  return true;
}

AuthenticationResult AuthenticatedParser::finish() {
  if (!begun_ || result_ != AuthenticationResult::READY) return result_;
  if ((!signedPayloadMode_ && !parser_.finish()) || (signedPayloadMode_ && payloadBytes_ == 0)) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::INVALID_CATALOG;
  }
  uint8_t digest[32];
  if (!finishDigest(sha_, digest)) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::CRYPTO_ERROR;
  }

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_pk_context key;
  mbedtls_pk_init(&key);
  const int parsed =
      mbedtls_pk_parse_public_key(&key, anchor_->subjectPublicKeyInfoDer, anchor_->subjectPublicKeyInfoDerBytes);
  if (parsed != 0) {
    mbedtls_pk_free(&key);
    catalog_.count = 0;
    return result_ = AuthenticationResult::INVALID_INPUT;
  }
  const auto* ec = mbedtls_pk_can_do(&key, MBEDTLS_PK_ECDSA) ? mbedtls_pk_ec(key) : nullptr;
  if (!ec || mbedtls_ecp_keypair_get_group_id(ec) != MBEDTLS_ECP_DP_SECP256R1) {
    mbedtls_pk_free(&key);
    catalog_.count = 0;
    return result_ = AuthenticationResult::UNSUPPORTED_KEY;
  }
  const int verified = mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), signature_, signatureBytes_);
  mbedtls_pk_free(&key);
  if (verified != 0) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::INVALID_SIGNATURE;
  }
#else
  const unsigned char* cursor = anchor_->subjectPublicKeyInfoDer;
  EVP_PKEY* key = d2i_PUBKEY(nullptr, &cursor, static_cast<long>(anchor_->subjectPublicKeyInfoDerBytes));
  if (!key || cursor != anchor_->subjectPublicKeyInfoDer + anchor_->subjectPublicKeyInfoDerBytes) {
    EVP_PKEY_free(key);
    catalog_.count = 0;
    return result_ = AuthenticationResult::INVALID_INPUT;
  }
  char group[32]{};
  size_t groupBytes = 0;
  const bool p256 =
      EVP_PKEY_is_a(key, "EC") == 1 &&
      EVP_PKEY_get_utf8_string_param(key, OSSL_PKEY_PARAM_GROUP_NAME, group, sizeof(group), &groupBytes) == 1 &&
      std::strcmp(group, "prime256v1") == 0;
  if (!p256) {
    EVP_PKEY_free(key);
    catalog_.count = 0;
    return result_ = AuthenticationResult::UNSUPPORTED_KEY;
  }
  EVP_PKEY_CTX* context = EVP_PKEY_CTX_new(key, nullptr);
  const bool setup =
      context && EVP_PKEY_verify_init(context) == 1 && EVP_PKEY_CTX_set_signature_md(context, EVP_sha256()) == 1;
  const int verified = setup ? EVP_PKEY_verify(context, signature_, signatureBytes_, digest, sizeof(digest)) : -1;
  EVP_PKEY_CTX_free(context);
  EVP_PKEY_free(key);
  if (!setup) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::CRYPTO_ERROR;
  }
  if (verified != 1) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::INVALID_SIGNATURE;
  }
#endif
  if (expectEqualDigest_ && std::memcmp(digest, expectedEqualDigest_, SEQUENCE_DIGEST_BYTES) != 0) {
    catalog_.count = 0;
    return result_ = AuthenticationResult::SEQUENCE_ROLLBACK;
  }
  std::memcpy(signedDigest_, digest, SEQUENCE_DIGEST_BYTES);
  return result_ = AuthenticationResult::OK;
}

VerifiedInstallSession::VerifiedInstallSession(const Options& options, SequenceStore& sequences, const Channel channel)
    : parser_(options), sequences_(sequences), channel_(channel) {}

AuthenticationResult VerifiedInstallSession::begin(const TrustAnchor& trustAnchor, const uint64_t sequence,
                                                   const uint8_t* signatureDer, const size_t signatureBytes) {
  SequenceSnapshot snapshot{};
  const SequenceStatus state = sequences_.load(channel_, snapshot);
  if (state != SequenceStatus::Empty && state != SequenceStatus::Ok) return AuthenticationResult::SEQUENCE_STATE_ERROR;
  const AuthenticationResult result =
      parser_.begin(trustAnchor, sequence, snapshot.sequence,
                    state == SequenceStatus::Ok && sequence == snapshot.sequence ? snapshot.signedDigest : nullptr,
                    signatureDer, signatureBytes);
  if (result == AuthenticationResult::READY) sequence_ = sequence;
  return result;
}

SequenceStatus VerifiedInstallSession::publishAndCommit(const PublishCallback publish, void* const context) {
  const Catalog* verified = parser_.catalog();
  if (!verified || !publish || published_) return SequenceStatus::IoError;
  published_ = true;
  if (!publish(*verified, context)) return SequenceStatus::InstallFailed;
  const uint8_t* digest = parser_.signedMessageDigest();
  return digest ? sequences_.commit(channel_, sequence_, digest) : SequenceStatus::IoError;
}
}  // namespace AssetCatalog
