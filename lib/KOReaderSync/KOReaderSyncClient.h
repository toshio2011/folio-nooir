#pragma once
#include <cstddef>
#include <cstdint>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
 * Optional document metadata sent alongside progress sync requests.
 * Mirrors the metadata object added in KOReader PR #15306.
 * The official sync server ignores this field; custom servers may use it.
 */
struct KOReaderMetadata {
  std::string filename;  // e.g. "my_book.epub"
  std::string title;     // Document title from EPUB metadata
  std::string authors;   // Author(s) from EPUB metadata
};

/**
 * Rich CrossPoint position sent alongside progress uploads. Maps 1:1 onto the
 * crosspoint-sync extended `position` object (see crosspoint-sync docs/API.md).
 * The official KOSync server ignores unknown fields; crosspoint-sync stores it
 * so CrossPoint<->CrossPoint sync is lossless instead of xpath-approximated.
 */
struct KOReaderRichPosition {
  uint32_t pctQ = 0;                       // Percentage quantized 0..1,000,000 (authoritative)
  uint16_t spineIndex = 0;                 // Spine (chapter) index
  uint16_t pageNumber = 0;                 // Page within spine (layout-dependent hint)
  uint16_t totalPages = 1;                 // Spine page count (layout-dependent hint)
  std::optional<uint16_t> paragraphIndex;  // Synthetic 1-based paragraph index
  std::string xpath;                       // KOReader-style xpath (server cap: 120 bytes)
};

/**
 * Progress data from KOReader sync server.
 */
struct KOReaderProgress {
  std::string document;                          // Document hash
  std::string progress;                          // XPath-like progress string
  float percentage;                              // Progress percentage (0.0 to 1.0)
  std::string device;                            // Device name
  std::string deviceId;                          // Device ID
  int64_t timestamp;                             // Unix timestamp of last update
  std::optional<KOReaderMetadata> metadata;      // Optional document metadata
  std::optional<KOReaderRichPosition> position;  // Optional rich position (crosspoint-sync servers only)
};

// One CrossPoint Sync change-feed record. The canonical document may have
// aliases after server-side matching; keep the remote position parked until a
// matching local book can be reconciled rather than silently overwriting it.
struct KOReaderProgressChange {
  static constexpr size_t MAX_ALIASES = 8;
  std::string document;
  std::string aliases[MAX_ALIASES];
  uint8_t aliasCount = 0;
  float percentage = 0;
  std::string progress;
  std::optional<KOReaderRichPosition> position;
  std::string device;
  int64_t timestamp = 0;
};

// Temporary zero-copy view into one validated progress-change response. The
// strings are valid only while the visitor is running; park or apply the data
// synchronously instead of retaining pointers into the response buffer.
struct KOReaderRichPositionView {
  uint32_t pctQ = 0;
  uint16_t spineIndex = 0;
  uint16_t pageNumber = 0;
  uint16_t totalPages = 1;
  std::optional<uint16_t> paragraphIndex;
  std::string_view xpath;
};

struct KOReaderProgressChangeView {
  static constexpr size_t MAX_ALIASES = KOReaderProgressChange::MAX_ALIASES;
  std::string_view document;
  std::array<std::string_view, MAX_ALIASES> aliases{};
  uint8_t aliasCount = 0;
  float percentage = 0;
  std::string_view progress;
  std::optional<KOReaderRichPositionView> position;
  std::string_view device;
  int64_t timestamp = 0;
};

struct KOReaderProgressChangesPage {
  uint32_t cursor = 0;
  bool more = false;
  uint8_t count = 0;
};

struct KOReaderRejectedSession {
  std::string id;
  std::string reason;
};

using KOReaderProgressChangeVisitor = bool (*)(const KOReaderProgressChangeView&, void* context);

/**
 * HTTP client for KOReader sync API.
 *
 * Base URL: https://sync.koreader.rocks:443/
 *
 * API Endpoints:
 *   GET /users/auth - Authenticate (validate credentials)
 *   GET /syncs/progress/:document - Get progress for a document
 *   PUT /syncs/progress - Update progress for a document
 *
 * Authentication:
 *   x-auth-user: username
 *   x-auth-key: MD5 hash of password
 */
class KOReaderSyncClient {
 public:
  enum Error {
    OK = 0,
    NO_CREDENTIALS,
    NETWORK_ERROR,
    AUTH_FAILED,
    SERVER_ERROR,
    JSON_ERROR,
    NOT_FOUND,
    LOW_MEMORY,
    USER_EXISTS,
    UNSUPPORTED,
    CANCELLED,
    ACCOUNT_MISMATCH
  };

  /**
   * Authenticate with the sync server (validate credentials).
   * @return OK on success, error code on failure
   */
  static Error authenticate();

  /**
   * Register a new account on the sync server using the stored credentials
   * (POST /users/create with the MD5 auth key — the server never sees the
   * plain password).
   * @return OK on success, USER_EXISTS if the username is taken
   */
  static Error createUser();

  /**
   * Get reading progress for a document.
   * @param documentHash The document hash (from KOReaderDocumentId)
   * @param outProgress Output: the progress data
   * @return OK on success, NOT_FOUND if no progress exists, error code on failure
   */
  static Error getProgress(const std::string& documentHash, KOReaderProgress& outProgress);

  /**
   * Update reading progress for a document.
   * @param progress The progress data to upload
   * @return OK on success, error code on failure
   */
  static Error updateProgress(const KOReaderProgress& progress);

  /**
   * Upload one reset-aware CrossPoint global reading-stat snapshot. The
   * caller supplies a bounded JSON body; success requires the server's
   * counter_ids capability acknowledgment.
   */
  static Error putGlobalStats(const std::string& jsonBody);

  /**
   * Upload one bounded batch of CrossPoint measured reading sessions. The
   * output contains only IDs explicitly acknowledged by the server.
   */
  static Error putReadingSessions(const std::string& jsonBody, std::vector<std::string>& acknowledgedIds,
                                  std::vector<KOReaderRejectedSession>& rejected);

  /** Stable per-reader identity sent with progress, feed and stats requests. */
  static std::string getDeviceId();

  /**
   * Read one bounded CrossPoint progress-change page. The visitor is called
   * only after the complete page has passed schema validation. If it stops,
   * earlier records may already have been handled; retrying from the old
   * cursor is safe and idempotent. The output cursor is committed only when
   * every record was accepted by the visitor.
   */
  static Error getProgressChanges(uint32_t since, KOReaderProgressChangeVisitor visitor, void* context,
                                  KOReaderProgressChangesPage& outPage);

  /**
   * Get human-readable error message.
   */
  static const char* errorString(Error error);

  /** HTTP status code from the last request (for diagnostics). */
  static int lastHttpCode;
};
