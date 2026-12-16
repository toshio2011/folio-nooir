#pragma once

#include <StreamingJsonParser.h>
#include <stddef.h>
#include <stdint.h>

#include "PluginHubOffline.h"

namespace PluginHubOffline {

// Keep a reader in activity-owned or static storage; its streaming parser is
// larger than a small firmware task's safe stack allowance. It reads only the
// small metadata fields needed for an offline catalog row.
// It does not inspect declared files, hashes, signatures, or executable code.
// A successfully parsed row is still unverified metadata.
class ManifestReader {
 public:
  static constexpr size_t kMaxManifestBytes = 4096;

  enum class Status : uint8_t { Ready, InvalidManifest, ManifestTooLarge };
  enum class SourceKind : uint8_t { DisplayManifest, DeviceManifest };

  explicit ManifestReader(const char* packageId);

  // Reuses the same activity-owned parser for the next local package.
  bool reset(const char* packageId);

  // Feed bounded chunks from a local manifest file. No complete file buffer is
  // retained, and no package files are opened by this parser.
  Status feed(const char* data, size_t length);

  // Adds an unverified display descriptor to the bounded in-memory catalog.
  // The catalog's normal validation remains authoritative for IDs and versions.
  Result finish(Catalog& catalog, SourceKind source = SourceKind::DisplayManifest, uint8_t surfaces = DisplayManifest);

 private:
  enum class Field : uint8_t { None, Name, Title, Version };

  static ManifestReader* self(void* context);
  static void onKey(void* context, const char* key, size_t length);
  static void onString(void* context, const char* value, size_t length);
  static void onNumber(void* context, const char* value, size_t length);
  static void onBool(void* context, bool value);
  static void onNull(void* context);
  static void onObjectStart(void* context);
  static void onObjectEnd(void* context);
  static void onArrayStart(void* context);
  static void onArrayEnd(void* context);

  void onScalar(bool isString, const char* value, size_t length);
  bool copyField(char* destination, size_t capacity, const char* value, size_t length);

  StreamingJsonParser parser_;
  char packageId_[kIdCapacity];
  char manifestName_[kIdCapacity];
  char title_[kNameCapacity];
  char version_[kVersionCapacity];
  size_t bytesRead_;
  uint8_t depth_;
  uint8_t fieldsSeen_;
  Field field_;
  bool rootSeen_;
  bool rootClosed_;
  bool finished_;
  bool invalid_;
};

}  // namespace PluginHubOffline
