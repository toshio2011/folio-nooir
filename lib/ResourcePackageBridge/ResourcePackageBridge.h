#pragma once

#include <cstddef>
#include <cstdint>

// Validates the metadata boundary between the Website's proposed resource
// catalog and the firmware's small, format-specific resource validators.
// This helper does not authenticate a catalog, fetch data, or authorize install.
namespace ResourcePackageBridge {
constexpr size_t MAX_PATH_BYTES = 240;
constexpr size_t MAX_ID_BYTES = 80;
constexpr size_t MAX_VERSION_BYTES = 40;
constexpr uint32_t MAX_LANGUAGE_BYTES = 64 * 1024;
constexpr uint32_t MAX_HYPHENATION_BYTES = 256 * 1024;
constexpr uint32_t MAX_BITMAP_FONT_BYTES = 4 * 1024 * 1024;
constexpr uint32_t MAX_NATIVE_FONT_BYTES = 8 * 1024 * 1024;
// Dictionary bundles are streamed to SD; this cap is not an in-memory limit.
constexpr uint32_t MAX_DICTIONARY_BYTES = 128 * 1024 * 1024;

struct WebsiteEntryView {
  const char* category = nullptr;
  const char* id = nullptr;
  const char* version = nullptr;
  const char* assetPath = nullptr;
  const char* sha256 = nullptr;
  const char* format = nullptr;
  const char* license = nullptr;
  const char* releaseTag = nullptr;
  const char* releaseAssetName = nullptr;
  uint64_t bytes = 0;
  // Bitmap faces are selected by exact point size. Native faces are scalable
  // and declare their supported range. Style bits are Regular/Bold/Italic/BoldItalic.
  uint8_t pointSize = 0;
  uint8_t minPointSize = 0;
  uint8_t maxPointSize = 0;
  uint8_t styleMask = 0;
  const char* const* compatibleDeviceIds = nullptr;
  size_t compatibleDeviceCount = 0;
  const char* const* compatibleFirmware = nullptr;
  size_t compatibleFirmwareCount = 0;
};

struct Target {
  const char* deviceId = nullptr;
  const char* firmware = nullptr;
};

enum class Kind : uint8_t { Language, Hyphenation, BitmapFont, NativeFont, Dictionary };
enum class Result : uint8_t {
  OK,
  INVALID_METADATA,
  UNSUPPORTED_CATEGORY,
  INCOMPATIBLE_TARGET,
  INVALID_PATH,
  INVALID_HASH,
  INVALID_SIZE,
};

struct Plan {
  Kind kind = Kind::Language;
  char id[MAX_ID_BYTES + 1]{};
  char version[MAX_VERSION_BYTES + 1]{};
  char assetPath[MAX_PATH_BYTES + 1]{};
  char sha256[65]{};
  char format[24]{};
  char license[24]{};
  char releaseTag[64]{};
  char releaseAssetName[80]{};
  uint32_t bytes = 0;
  uint8_t pointSize = 0;
  uint8_t minPointSize = 0;
  uint8_t maxPointSize = 0;
  uint8_t styleMask = 0;
};
static_assert(sizeof(Plan) <= 640, "Resource transfer plan exceeds the bounded stack budget");

// Call only after the catalog's independent authenticity check succeeds.
// The result is a bounded transfer plan, never an install decision. Pack bytes
// still require exact size/hash checks and the existing format validator.
Result makePlan(const WebsiteEntryView& entry, const Target& target, Plan& output);
bool buildReleaseAssetUrl(const Plan& plan, char* output, size_t capacity);
}  // namespace ResourcePackageBridge
