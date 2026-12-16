#pragma once

#include <cstddef>
#include <cstdint>

// Wire contract: docs/asset-catalog-contract-v1.md. Portable, allocation-free.
namespace AssetCatalog {
constexpr size_t MAX_CATALOG_BYTES = 8192;
constexpr size_t MAX_CATALOG_PATH = 192;
constexpr size_t MAX_ENTRIES = 48;
constexpr size_t MAX_HYPHENATION_ENTRIES = 9;
constexpr uint32_t MAX_ASSET_BYTES = 128u * 1024u * 1024u;
constexpr uint32_t MAX_TRANSLATION_BYTES = 64u * 1024u;
constexpr uint32_t MAX_HYPHENATION_BYTES = 256u * 1024u;
constexpr uint32_t MAX_BITMAP_FONT_BYTES = 4u * 1024u * 1024u;
constexpr uint32_t MAX_NATIVE_FONT_BYTES = 8u * 1024u * 1024u;
constexpr uint8_t DEVICE_X3 = 1u << 0;
constexpr uint8_t DEVICE_ORIGINAL_X4 = 1u << 1;
constexpr uint8_t DEVICE_X4_PRO = 1u << 2;
constexpr uint8_t DEVICE_X4_CLASSIC = 1u << 3;
constexpr uint8_t DEVICE_PICCO = 1u << 4;
constexpr uint8_t ALL_DEVICE_BITS = DEVICE_X3 | DEVICE_ORIGINAL_X4 | DEVICE_X4_PRO | DEVICE_X4_CLASSIC | DEVICE_PICCO;
enum class Kind : uint8_t { Hyphenation, Translation, BitmapFont, NativeFont, Dictionary };
enum class Channel : uint8_t { Stable, Rc };
struct Entry {
  char code[32] = {};
  char name[96] = {};
  char sha256[65] = {};
  char previous[65] = {};
  char version[16] = {};
  char assetFormat[16] = {};
  char license[24] = {};
  uint32_t bytes = 0;
  uint8_t devices = 0;
  uint8_t pointSize = 0;
  uint8_t minPointSize = 0;
  uint8_t maxPointSize = 0;
  uint8_t styleMask = 0;
};
// Shared catalog contract retained after selecting one asset.
struct Metadata {
  Kind kind = Kind::Hyphenation;
  Channel channel = Channel::Stable;
  char revision[41] = {};
  char source[65] = {};
  char keyset[65] = {};
  char firmware[24] = {};
  uint8_t schema = 1;
};
struct Selection : Metadata {
  Entry entry;
};
static_assert(sizeof(Selection) <= 544, "Selected asset exceeds C3 metadata budget");
struct Catalog : Metadata {
  Entry entries[MAX_ENTRIES] = {};
  size_t count = 0;
};
struct Options {
  Kind expectedKind = Kind::Hyphenation;
  uint8_t schema = 1;
  Channel expectedChannel = Channel::Stable;
  const char* expectedSource = nullptr;
  const char* expectedKeyset = nullptr;
  const char* expectedFirmware = nullptr;
  uint8_t deviceMask = 0;
  bool (*supportedTranslation)(const char* code, void* context) = nullptr;
  void* context = nullptr;
  // Legacy one-entry Finnish endpoint. Current Nooir CPHY v1 catalogs include
  // Finnish in their standard nine-language registry.
  bool finnishSupplement = false;
};

// Translation discovery is scoped to the firmware contract; hyphenation stays shared.
bool catalogPath(const Options& options, char* output, size_t capacity);

// Caller owns catalog and options' pointed-to data for the parser lifetime.
// Allocate the catalog once with makeUniqueNoThrow, never on a device task stack.
// Partial output is untrusted: only consume it after finish() returns true.
class Parser {
 public:
  Parser(Catalog& catalog, const Options& options);
  bool feed(const char* bytes, size_t size);
  bool finish();
  const char* error() const { return error_; }
  size_t receivedBytes() const { return received_; }

 private:
  enum class State : uint8_t {
    Start,
    RootKeyOrEnd,
    RootKey,
    RootColon,
    RootValue,
    RootCommaOrEnd,
    EntryOrEnd,
    Entry,
    ArrayCommaOrEnd,
    EntryKeyOrEnd,
    EntryKey,
    EntryColon,
    EntryValue,
    EntryCommaOrEnd,
    Done
  };
  enum class Lex : uint8_t { None, String, Escape, Unicode, LowSlash, LowU, Number };
  enum Field : uint8_t {
    Schema,
    KindField,
    ChannelField,
    Revision,
    Format,
    Requires,
    Notices,
    Sources,
    Firmware,
    Entries,
    Source,
    Keyset,
    Code,
    Bytes,
    Sha256,
    Previous,
    Name,
    Version,
    AssetFormat,
    License,
    Devices,
    PointSize,
    MinPointSize,
    MaxPointSize,
    StyleMask,
    Invalid
  };
  Catalog& catalog_;
  Options options_;
  const char* error_ = nullptr;
  size_t received_ = 0;
  State state_ = State::Start;
  Lex lex_ = Lex::None;
  Field field_ = Invalid;
  uint32_t rootFields_ = 0;
  uint32_t entryFields_ = 0;
  char token_[96] = {};
  size_t tokenSize_ = 0;
  uint32_t number_ = 0;
  uint32_t utf8Value_ = 0;
  uint32_t utf8Minimum_ = 0;
  uint16_t unicode_ = 0;
  uint16_t highSurrogate_ = 0;
  uint8_t utf8Remaining_ = 0;
  uint8_t unicodeDigits_ = 0;
  bool zeroNumber_ = false;
  bool finished_ = false;
  bool fail(const char* reason);
  bool consume(uint8_t ch);
  bool punctuation(uint8_t ch);
  bool append(uint8_t ch);
  bool appendCodepoint(uint32_t cp);
  bool stringComplete();
  bool numberComplete();
  bool keyComplete(bool entry);
  bool beginEntry();
  bool endEntry();
  bool endRoot();
};

static_assert(sizeof(Catalog) + sizeof(Parser) < 16384, "Catalog plus parser exceeds C3 memory budget");

// Use only with successfully parsed catalogs. Returns false on short output.
bool immutableAssetPath(const Metadata& catalog, const Entry& entry, char* output, size_t capacity);
bool compatible(const Metadata& catalog, const Entry& entry, const char* firmware, uint8_t deviceMask);
enum class SourceStatus : uint8_t { Current, Previous, Different };
SourceStatus classifySource(const Entry& entry, const char* actualSha256);
}  // namespace AssetCatalog
