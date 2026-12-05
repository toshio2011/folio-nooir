#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Logging.h>

#include <mutex>
#include <string>
#include <cstring>

#include "PersistableStorePolicy.h"

/**
 * @brief Non-template core of PersistableStore.
 *
 * All ArduinoJson parse/serialize machinery is instantiated once here (in
 * PersistableStore.cpp) instead of in every store's translation unit. GCC
 * emits the JSON serializer/parser templates as local .isra clones per TU
 * (~0.5KB each), so keeping serializeJson/deserializeJson out of the stores
 * is what makes the abstraction flash-neutral.
 */
class PersistableStoreBase {
 protected:
  PersistableStoreBase() = default;
  ~PersistableStoreBase() = default;

  // Serializes saveToFile/loadFromFile against each other across FreeRTOS
  // tasks, so the JSON snapshot cannot tear mid-serialize and two concurrent
  // saves cannot write their documents out of order. Concurrent saves are
  // reachable: the web server task saves settings while the main task can too.
  //
  // It is deliberately held across the SD write. That is safe only because the
  // read path does NOT take it — derived stores build their snapshots (e.g.
  // CrossPointSettings::statusBarSpec) unlocked. If you ever lock this mutex on
  // a read path, you put it on the render path and stall rendering behind SD
  // I/O, and you create a storeMutex/storageMutex ordering hazard. Don't.
  mutable std::mutex storeMutex;

  // fromJson() implementations call this (instead of saveToFile()) when the
  // on-disk JSON used a legacy shape that was upgraded in memory.
  // loadFromFile() performs the save after releasing storeMutex; calling
  // saveToFile() from inside fromJson() would deadlock on storeMutex.
  void requestResave() { resaveRequested = true; }

  bool resaveRequested = false;
  mutable uint64_t lastSettingsFingerprint = 0;
  mutable bool hasLastSettingsFingerprint = false;
  // True only when this store parsed its current primary successfully or
  // committed a byte-validated replacement during this boot.
  mutable bool primaryFileKnownValid = false;

 public:
  // Public so non-store JSON files (e.g. per-book bookmarks) can reuse them
  // instead of instantiating serializeJson/deserializeJson in their own TU —
  // that per-TU duplication is exactly what this class exists to prevent.

  // Serializes doc and writes it to path (ensures /.crosspoint exists). Logs on failure.
  static bool writeDocToFile(const char* path, const JsonDocument& doc);

  // For a live store whose primary was validated during load or a prior
  // atomic commit. The temporary file is still fully validated before the
  // current primary is moved into the rollback path.
  static bool writeDocToFileWithKnownValidPrimary(const char* path, const JsonDocument& doc);

  // Recent history recovered from its backup must keep that validated backup
  // while replacing a damaged primary. The temporary candidate is preserved
  // beside it until a later successful history save.
  static bool writeRecoveredRecentBooksDocToFile(const char* path, const JsonDocument& doc);

  // Settings saves reached through the live settings singleton can use the
  // result of its last real load to avoid rereading primary/backup/temp on
  // every changed save. Unknown or recovery states retain the full checked
  // path. Direct writes intentionally keep the full checked behavior.
  static bool writeSettingsDocToFile(const char* path, const JsonDocument& doc);
  static void observeSettingsLoad(const persistable::SettingsLoadReport& report, bool loadSucceeded);
  static void invalidateSettingsValidationCache();

  // Reads path and parses it into doc. Returns false silently when the file
  // does not exist (expected on first boot); logs on read/parse failure.
  static bool readDocFromFile(const char* path, JsonDocument& doc,
                              persistable::SettingsLoadReport* settingsReport = nullptr,
                              bool* primaryCandidateSelected = nullptr, size_t maxBytes = 0);

  // Recover only after every existing settings candidate was completely read
  // and found malformed. Originals are renamed to unique non-overwriting
  // quarantine names before the defaults are written.
  static bool recoverMalformedSettings(const char* path, const JsonDocument& defaults,
                                       const persistable::SettingsLoadReport& report);

  // Settings files have no global schema number.  Validation therefore uses
  // two long-lived, independent serializer identities rather than requiring
  // a version-specific complete field set.  Empty/profile/wrong-root JSON and
  // trivial recognized-key fragments must not replace a useful candidate.
  static bool isSemanticallyValidSettingsDocument(JsonVariantConst doc);
  static uint64_t fingerprintDoc(const JsonDocument& doc, size_t* serializedBytes = nullptr);

 protected:
  /**
   * Helper function for extracting an obfuscated password from a JSON value.
   * Accepts JsonVariantConst so callers can pass either a whole JsonDocument
   * or a JsonObject element (e.g. inside an array iteration).
   * If the decoded password requires a resave (e.g. from plaintext fallback), `needsResave` is set to true.
   */
  static std::string extractPassword(JsonVariantConst doc, bool& needsResave);
};

/**
 * @brief Base class for persistable singletons using CRTP.
 *
 * Derived classes must provide:
 * - A private default constructor
 * - friend class PersistableStore<Derived>;
 * - static const char* getFilePath();
 * - void toJson(JsonDocument& doc) const;
 * - bool fromJson(JsonVariantConst doc);
 *
 * Note for implementers: read string values as `const char*` (e.g.
 * `obj["name"] | ""`), never as `| std::string("")` — ArduinoJson's
 * std::string converter drags a per-TU copy of the whole JSON serializer
 * into flash via its serializeJson fallback.
 *
 * Concurrency: saveToFile/loadFromFile lock storeMutex, so toJson/fromJson
 * always run under it. fromJson must signal legacy-shape upgrades with
 * requestResave(), never by calling saveToFile() directly (deadlock).
 */
template <typename T>
class PersistableStore : public PersistableStoreBase {
 protected:
  PersistableStore() = default;
  ~PersistableStore() = default;

 public:
  // Delete copy constructor and assignment
  PersistableStore(const PersistableStore&) = delete;
  PersistableStore& operator=(const PersistableStore&) = delete;

  static T& getInstance() {
    static T instance;
    return instance;
  }

  bool saveToFile() const {
    std::lock_guard<std::mutex> lock(storeMutex);
    const uint32_t startedUs = micros();
    JsonDocument doc;
    static_cast<const T*>(this)->toJson(doc);
    const bool settingsStore = std::strcmp(T::getFilePath(), "/.crosspoint/settings.json") == 0;
    size_t serializedBytes = 0;
    const uint64_t fingerprint = fingerprintDoc(doc, &serializedBytes);
    if (settingsStore && hasLastSettingsFingerprint && fingerprint == lastSettingsFingerprint) {
      LOG_INF("PERSIST", "save_result=unchanged elapsed_us=%lu bytes=%lu",
              static_cast<unsigned long>(micros() - startedUs), static_cast<unsigned long>(serializedBytes));
      return true;
    }

    const bool saved = settingsStore ? writeSettingsDocToFile(T::getFilePath(), doc)
                         : primaryFileKnownValid
                             ? writeDocToFileWithKnownValidPrimary(T::getFilePath(), doc)
                             : writeDocToFile(T::getFilePath(), doc);
    if (!settingsStore) primaryFileKnownValid = saved;
    if (settingsStore) {
      if (saved) {
        lastSettingsFingerprint = fingerprint;
        hasLastSettingsFingerprint = true;
      } else {
        // An uncertain commit must be revalidated by the full atomic path.
        hasLastSettingsFingerprint = false;
      }
      LOG_INF("PERSIST", "save_result=%s elapsed_us=%lu bytes=%lu",
              saved ? "written" : "failed", static_cast<unsigned long>(micros() - startedUs),
              static_cast<unsigned long>(serializedBytes));
    }
    return saved;
  }

  bool loadFromFile(persistable::SettingsLoadReport* settingsReport = nullptr) {
    bool ok;
    bool doResave;
    persistable::SettingsLoadReport localSettingsReport;
    persistable::SettingsLoadReport* report = settingsReport ? settingsReport : &localSettingsReport;
    bool primaryCandidateSelected = false;
    {
      std::lock_guard<std::mutex> lock(storeMutex);
      resaveRequested = false;
      hasLastSettingsFingerprint = false;
      primaryFileKnownValid = false;
      JsonDocument doc;
      if (!readDocFromFile(T::getFilePath(), doc, report, &primaryCandidateSelected)) {
        if (std::strcmp(T::getFilePath(), "/.crosspoint/settings.json") == 0) {
          observeSettingsLoad(*report, false);
        }
        return false;
      }
      ok = static_cast<T*>(this)->fromJson(doc.as<JsonVariantConst>());
      // Read the flag under the lock that guards the fromJson() that set it.
      doResave = resaveRequested;
      resaveRequested = false;
      const bool settingsStore = std::strcmp(T::getFilePath(), "/.crosspoint/settings.json") == 0;
      const bool trustedSettingsSource = !settingsStore ||
          (report->selected == 0 && report->candidates[0] == persistable::SettingsCandidateResult::Valid &&
           !report->hasReadError() && !report->hasIncompatibleCandidate());
      if (settingsStore) observeSettingsLoad(*report, ok);
      primaryFileKnownValid = ok && !doResave && primaryCandidateSelected;
      if (ok && !doResave && trustedSettingsSource) {
        JsonDocument canonical;
        static_cast<T*>(this)->toJson(canonical);
        lastSettingsFingerprint = fingerprintDoc(canonical);
        hasLastSettingsFingerprint = true;
      }
    }
    // Deliberately outside the lock: saveToFile() takes storeMutex itself.
    if (ok && doResave) {
      if (report->hasIncompatibleCandidate() || report->hasReadError()) {
        LOG_ERR("PERSIST", "Skipped migration save for %s to preserve uncertain settings candidates",
                T::getFilePath());
      } else if (!saveToFile()) {
        LOG_ERR("PERSIST", "Failed to resave %s after format update", T::getFilePath());
      }
    }
    return ok;
  }

  // Call after settings are changed by a writer outside this store (for
  // example, the Web Settings endpoint). The next save then validates the
  // on-disk candidates once before restoring the no-read fast path.
  void invalidatePersistenceCache() const {
    std::lock_guard<std::mutex> lock(storeMutex);
    hasLastSettingsFingerprint = false;
    primaryFileKnownValid = false;
    if (std::strcmp(T::getFilePath(), "/.crosspoint/settings.json") == 0) {
      invalidateSettingsValidationCache();
    }
  }
};
