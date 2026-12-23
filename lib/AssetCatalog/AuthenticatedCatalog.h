#pragma once

#include "AssetCatalog.h"
#include "SequenceStore.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

namespace AssetCatalog {

constexpr size_t SIGNING_KEY_ID_HEX_BYTES = 64;
constexpr size_t SIGNING_MAX_SPKI_DER_BYTES = 160;
constexpr size_t SIGNING_MAX_ECDSA_DER_BYTES = 80;
constexpr size_t MAX_SIGNED_PAYLOAD_BYTES = 64 * 1024;

struct TrustAnchor {
  // SHA-256(SPKI DER), exactly 64 lowercase hexadecimal characters.
  const char* keyId = nullptr;
  const uint8_t* subjectPublicKeyInfoDer = nullptr;
  size_t subjectPublicKeyInfoDerBytes = 0;
};

enum class AuthenticationResult : uint8_t {
  READY,
  OK,
  INVALID_INPUT,
  SEQUENCE_ROLLBACK,
  KEY_ID_MISMATCH,
  UNSUPPORTED_KEY,
  INVALID_SIGNATURE,
  CRYPTO_ERROR,
  INVALID_CATALOG,
  SEQUENCE_STATE_ERROR,
};

// A signature's domain is part of its wire contract. Firmware manifests use a
// distinct purpose even when they share the P-256/SHA-256 verifier backend.
// The caller must still supply the OTA-only TrustAnchor; this enum does not
// select or provision a key.
enum class SigningPurpose : uint8_t { ResourceCatalog, FirmwareManifest };

// Authenticates the exact catalog byte stream in a versioned, domain-separated
// envelope. Callers must persist sequence only after the associated resource
// transaction commits; this class does not perform storage writes or enable
// network installation.
class AuthenticatedParser {
 public:
  explicit AuthenticatedParser(const Options& options);
  ~AuthenticatedParser();
  AuthenticatedParser(const AuthenticatedParser&) = delete;
  AuthenticatedParser& operator=(const AuthenticatedParser&) = delete;

  AuthenticationResult begin(const TrustAnchor& trustAnchor, uint64_t sequence, uint64_t highestAcceptedSequence,
                             const uint8_t* signatureDer, size_t signatureBytes);
  AuthenticationResult begin(const TrustAnchor& trustAnchor, uint64_t sequence, uint64_t highestAcceptedSequence,
                             const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES], const uint8_t* signatureDer,
                             size_t signatureBytes);
  // Authenticate an alternate bounded JSON schema while its existing strict
  // parser consumes the same bytes. No AssetCatalog is returned in this mode.
  AuthenticationResult beginSignedPayload(const TrustAnchor& trustAnchor, uint64_t sequence,
                                          uint64_t highestAcceptedSequence, const uint8_t* signatureDer,
                                          size_t signatureBytes);
  AuthenticationResult beginSignedPayload(const TrustAnchor& trustAnchor, uint64_t sequence,
                                          uint64_t highestAcceptedSequence,
                                          const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES],
                                          const uint8_t* signatureDer, size_t signatureBytes);
  AuthenticationResult beginSignedPayload(const TrustAnchor& trustAnchor, uint64_t sequence,
                                          uint64_t highestAcceptedSequence, const uint8_t* signatureDer,
                                          size_t signatureBytes, SigningPurpose purpose);
  bool feed(const char* bytes, size_t size);
  AuthenticationResult finish();
  const Catalog* catalog() const {
    return result_ == AuthenticationResult::OK && !signedPayloadMode_ ? &catalog_ : nullptr;
  }
  const uint8_t* signedMessageDigest() const { return result_ == AuthenticationResult::OK ? signedDigest_ : nullptr; }
  const char* error() const { return parser_.error(); }
  size_t receivedBytes() const { return parser_.receivedBytes(); }

 private:
  AuthenticationResult beginForPurpose(const TrustAnchor& trustAnchor, uint64_t sequence,
                                       uint64_t highestAcceptedSequence,
                                       const uint8_t equalSequenceDigest[SEQUENCE_DIGEST_BYTES],
                                       const uint8_t* signatureDer, size_t signatureBytes, SigningPurpose purpose);
  Catalog catalog_{};
  Parser parser_;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_sha256_context sha_{};
#else
  EVP_MD_CTX* sha_ = nullptr;
#endif
  const TrustAnchor* anchor_ = nullptr;
  const uint8_t* signature_ = nullptr;
  size_t signatureBytes_ = 0;
  uint64_t sequence_ = 0;
  uint8_t expectedEqualDigest_[SEQUENCE_DIGEST_BYTES]{};
  uint8_t signedDigest_[SEQUENCE_DIGEST_BYTES]{};
  bool expectEqualDigest_ = false;
  bool signedPayloadMode_ = false;
  size_t payloadBytes_ = 0;
  AuthenticationResult result_ = AuthenticationResult::INVALID_INPUT;
  bool begun_ = false;
};

// Public for key enrollment and host tests. Output is always NUL terminated.
bool fingerprint(const uint8_t* subjectPublicKeyInfoDer, size_t derBytes, char output[65]);

static_assert(sizeof(AuthenticatedParser) < 16384, "Authenticated catalog parser exceeds the C3 memory budget");

// Couples signature verification to durable per-channel anti-rollback state.
// The publish callback must use the resource category's existing validator and
// crash-safe installer, and return true only after its commit is durable.
class VerifiedInstallSession {
 public:
  using PublishCallback = bool (*)(const Catalog& catalog, void* context);

  VerifiedInstallSession(const Options& options, SequenceStore& sequences, Channel channel);
  AuthenticationResult begin(const TrustAnchor& trustAnchor, uint64_t sequence, const uint8_t* signatureDer,
                             size_t signatureBytes);
  bool feed(const char* bytes, size_t size) { return parser_.feed(bytes, size); }
  AuthenticationResult finish() { return parser_.finish(); }
  const Catalog* catalog() const { return parser_.catalog(); }
  SequenceStatus publishAndCommit(PublishCallback publish, void* context);

 private:
  AuthenticatedParser parser_;
  SequenceStore& sequences_;
  Channel channel_;
  uint64_t sequence_ = 0;
  bool published_ = false;
};

static_assert(sizeof(VerifiedInstallSession) < 16384, "Verified resource session exceeds the C3 memory budget");
}  // namespace AssetCatalog
