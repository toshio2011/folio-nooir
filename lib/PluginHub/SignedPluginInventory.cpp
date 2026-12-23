#include "SignedPluginInventory.h"

#include <array>
#include <limits>
#include <new>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/base64.h>
#endif

#include "PluginPackageVerifier.h"

namespace PluginHubOffline {
namespace {
using Text = std::string_view;
using AssetCatalog::AuthenticationResult;
using AssetCatalog::SequenceSnapshot;
using AssetCatalog::SequenceStatus;

constexpr size_t kMaxPlugins = 128;
constexpr size_t kMaxEnvelopeBytes = 1024;

bool digit(char c) { return c >= '0' && c <= '9'; }
bool lower(char c) { return c >= 'a' && c <= 'z'; }
bool alnum(char c) { return digit(c) || lower(c) || (c >= 'A' && c <= 'Z'); }
bool unreserved(char c) { return alnum(c) || c == '-' || c == '_' || c == '.' || c == '~'; }

bool relativePath(Text path) {
  if (path.empty() || path.size() >= AssetCatalog::MAX_CATALOG_PATH) return false;
  while (true) {
    const size_t slash = path.find('/');
    const auto part = path.substr(0, slash);
    if (part.empty() || part == "." || part == "..") return false;
    for (char c : part)
      if (!unreserved(c)) return false;
    if (slash == Text::npos) return true;
    path.remove_prefix(slash + 1);
  }
}

Text origin(Text url) {
  if (url.substr(0, 8) != "https://") return {};
  const auto slash = url.find('/', 8);
  if (slash == Text::npos || slash == 8) return {};
  for (char c : url.substr(8, slash - 8))
    if (!alnum(c) && c != '-' && c != '.') return {};
  return url.substr(0, slash);
}

bool decodeHex(Text input, uint8_t (&output)[32]) {
  if (input.size() != 64) return false;
  const auto nibble = [](char c) { return digit(c) ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
  for (size_t i = 0; i < 32; ++i) {
    const int high = nibble(input[2 * i]);
    const int low = nibble(input[2 * i + 1]);
    if (high < 0 || low < 0) return false;
    output[i] = static_cast<uint8_t>((high << 4) | low);
  }
  return true;
}

bool positiveNumber(Text text, uint64_t& value) {
  if (text.empty() || text.front() == '0') return false;
  value = 0;
  for (char c : text) {
    if (!digit(c) || value > (std::numeric_limits<uint64_t>::max() - (c - '0')) / 10) return false;
    value = value * 10 + (c - '0');
  }
  return true;
}

// All v1 fields use unescaped ASCII tokens. The publisher applies the same
// wire restriction, so slices can refer directly to the owned signed bytes.
class Json {
 public:
  explicit Json(Text input) : remaining_(input) {}
  Text remaining() const { return remaining_; }
  bool done() {
    whitespace();
    return remaining_.empty();
  }
  bool take(char c) {
    whitespace();
    if (remaining_.empty() || remaining_.front() != c) return false;
    remaining_.remove_prefix(1);
    return true;
  }
  bool string(Text& value) {
    if (!take('"')) return false;
    const size_t end = remaining_.find('"');
    if (end == Text::npos) return false;
    value = remaining_.substr(0, end);
    for (char c : value)
      if (c < ' ' || c > '~' || c == '\\') return false;
    remaining_.remove_prefix(end + 1);
    return true;
  }
  bool number(uint64_t& value) {
    whitespace();
    size_t end = 0;
    while (end < remaining_.size() && digit(remaining_[end])) ++end;
    const auto token = remaining_.substr(0, end);
    remaining_.remove_prefix(end);
    return positiveNumber(token, value);
  }
  template <size_t N, typename Read>
  bool object(const char* const (&keys)[N], Read read, const unsigned requiredMask = (1u << N) - 1u) {
    if (!take('{')) return false;
    unsigned seen = 0;
    for (size_t member = 0; member < N; ++member) {
      Text key;
      if (member && !take(',')) return take('}') && (seen & requiredMask) == requiredMask;
      if (!member && take('}')) return (seen & requiredMask) == requiredMask;
      if (!string(key) || !take(':')) return false;
      size_t index = 0;
      while (index < N && key != keys[index]) ++index;
      if (index == N || (seen & (1u << index)) || !read(index)) return false;
      seen |= 1u << index;
      if (take('}')) return (seen & requiredMask) == requiredMask;
    }
    return false;
  }

  template <typename Read>
  bool array(size_t maximum, bool allowEmpty, Read read) {
    if (!take('[')) return false;
    if (take(']')) return allowEmpty;
    for (size_t index = 0; index < maximum; ++index) {
      if (!read(index)) return false;
      if (take(']')) return true;
      if (!take(',')) return false;
    }
    return false;
  }

 private:
  Text remaining_;
  void whitespace() {
    const auto begin = remaining_.find_first_not_of(" \r\n\t");
    remaining_.remove_prefix(begin == Text::npos ? remaining_.size() : begin);
  }
};

struct Envelope {
  uint64_t sequence = 0;
  uint8_t digest[32]{};
  uint8_t signature[AssetCatalog::SIGNING_MAX_ECDSA_DER_BYTES]{};
  size_t signatureBytes = 0;
};

bool decodeSignature(Text base64, Envelope& envelope) {
  if (base64.empty() || base64.size() > 108 || base64.size() % 4) return false;
  const size_t padding = base64.back() == '=' ? (base64[base64.size() - 2] == '=' ? 2 : 1) : 0;
  const auto data = base64.substr(0, base64.size() - padding);
  for (char c : data)
    if (!alnum(c) && c != '+' && c != '/') return false;
  if (base64.size() / 4 * 3 - padding > sizeof(envelope.signature)) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  return mbedtls_base64_decode(envelope.signature, sizeof(envelope.signature), &envelope.signatureBytes,
                               reinterpret_cast<const uint8_t*>(base64.data()), base64.size()) == 0;
#else
  // EVP writes the padded byte count even when the decoded DER is shorter.
  uint8_t padded[81];
  const int count = EVP_DecodeBlock(padded, reinterpret_cast<const uint8_t*>(base64.data()), base64.size());
  if (count < 0) return false;
  envelope.signatureBytes = static_cast<size_t>(count) - padding;
  std::memcpy(envelope.signature, padded, envelope.signatureBytes);
  return true;
#endif
}

bool readEnvelope(Text input, Text keyId, Envelope& envelope) {
  if (input.size() > kMaxEnvelopeBytes) return false;
  Json json(input);
  constexpr const char* keys[] = {"schema", "sequence", "keyId", "catalogSha256", "signatureDerBase64", "activation"};
  return json.object(keys, [&](size_t field) {
    Text value;
    if (!json.string(value)) return false;
    switch (field) {
      case 0:
        return value == "nooir.plugin.inventory.signature.v1";
      case 1:
        return positiveNumber(value, envelope.sequence);
      case 2:
        return value == keyId;
      case 3:
        return decodeHex(value, envelope.digest);
      case 4:
        return decodeSignature(value, envelope);
      case 5:
        return value == "disabled-until-owner-approved";
    }
    return false;
  }) && json.done();
}

bool exactToken(Text value, size_t max, bool allowPlus) {
  if (value.empty() || value.size() > max) return false;
  for (char c : value)
    if (!alnum(c) && c != '-' && c != '_' && c != '.' && !(allowPlus && c == '+')) return false;
  return true;
}

bool matchCompatibility(Json& json, Text requested, bool& matches) {
  const auto list = json.remaining();
  return json.array(AssetCatalog::MAX_SIGNED_PAYLOAD_BYTES, false, [&](size_t index) {
    Text value;
    if (!json.string(value) || !exactToken(value, 31, true)) return false;
    // Prior elements contain only quoted tokens. Search for the full quoted
    // value so a prefix or suffix of another compatibility ID cannot match.
    if (index) {
      const auto prior = list.substr(0, value.data() - list.data() - 1);
      const Text quoted(value.data() - 1, value.size() + 2);
      if (prior.find(quoted) != Text::npos) return false;
    }
    matches |= value == requested;
    return true;
  });
}

struct File {
  Text name;
  Text path;
  uint32_t bytes = 0;
  uint8_t digest[32]{};
};

bool readFile(Json& json, File& file) {
  constexpr const char* keys[] = {"name", "path", "bytes", "sha256"};
  return json.object(keys, [&](size_t field) {
    Text value;
    uint64_t bytes;
    switch (field) {
      case 0:
        return json.string(file.name) && exactToken(file.name, 127, false) && file.name.front() != '.' &&
               file.name.back() != '.';
      case 1:
        return json.string(file.path) && relativePath(file.path);
      case 2:
        if (!json.number(bytes) || bytes > PluginPackageVerifier::kMaxPackageBytes) return false;
        file.bytes = static_cast<uint32_t>(bytes);
        return true;
      case 3:
        return json.string(value) && decodeHex(value, file.digest);
    }
    return false;
  });
}

bool sameFatName(Text a, Text b) {
  if (a.size() != b.size()) return false;
  const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; };
  for (size_t i = 0; i < a.size(); ++i)
    if (fold(a[i]) != fold(b[i])) return false;
  return true;
}

struct Plugin {
  Text id;
  Text version;
  size_t fileCount = 0;
  InventorySource source = InventorySource::NooirRelease;
  bool compatible = false;
  uint32_t declaredCapabilities = 0;
};

bool readPlugin(Json& json, Plugin& plugin, Text device, Text firmware, File* workspace) {
  bool deviceMatches = false, firmwareMatches = false;
  constexpr const char* keys[] = {"id", "version", "source", "devices", "firmware", "files", "capabilities"};
  const bool valid = json.object(
      keys,
      [&](size_t field) {
        switch (field) {
          case 0:
            if (!json.string(plugin.id) || !exactToken(plugin.id, kInventoryIdCapacity - 1, false) ||
                !(digit(plugin.id.front()) || lower(plugin.id.front())))
              return false;
            for (char c : plugin.id)
              if (!digit(c) && !lower(c) && c != '-' && c != '.' && c != '_') return false;
            return true;
          case 1:
            return json.string(plugin.version) && exactToken(plugin.version, kInventoryVersionCapacity - 1, true);
          case 2: {
            Text source;
            if (!json.string(source)) return false;
            if (source == "crosspoint") plugin.source = InventorySource::CrossPointHub;
            return source == "nooir" || source == "crosspoint";
          }
          case 3:
            return matchCompatibility(json, device, deviceMatches);
          case 4:
            return matchCompatibility(json, firmware, firmwareMatches);
          case 5: {
            uint32_t total = 0;
            const bool validFiles = json.array(kMaxAuthenticatedInventoryFiles, false, [&](size_t index) {
              auto& file = workspace[index];
              if (!readFile(json, file) || file.bytes > PluginPackageVerifier::kMaxPackageBytes - total) return false;
              ++plugin.fileCount;
              total += file.bytes;
              for (size_t prior = 0; prior < index; ++prior)
                if (sameFatName(file.name, workspace[prior].name)) return false;
              return true;
            });
            return validFiles;
          }
          case 6:
            return json.array(32, true, [&](size_t) {
              Text capability;
              if (!json.string(capability)) return false;
              uint32_t bit = 0;
              if (capability == "ReaderMetadataRead")
                bit = ReaderMetadataRead;
              else if (capability == "ReaderProgressEventsV1")
                bit = ReaderProgressEventsV1;
              else
                return false;
              if (plugin.declaredCapabilities & bit) return false;
              plugin.declaredCapabilities |= bit;
              return true;
            });
        }
        return false;
      },
      0x3fu);
  plugin.compatible = deviceMatches && firmwareMatches;
  return valid;
}

bool hashPayload(Text payload, uint8_t (&digest)[32]) {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  return mbedtls_sha256(reinterpret_cast<const uint8_t*>(payload.data()), payload.size(), digest, 0) == 0;
#else
  unsigned int size = 0;
  return EVP_Digest(payload.data(), payload.size(), digest, &size, EVP_sha256(), nullptr) == 1 &&
         size == sizeof(digest);
#endif
}

void copyToken(char* output, Text token) {
  std::memcpy(output, token.data(), token.size());
  output[token.size()] = '\0';
}
}  // namespace

struct SignedPluginInventory::Snapshot {
  std::unique_ptr<const char[]> payload;
  size_t payloadSize = 0;
  Envelope envelope;
  uint8_t signedDigest[32]{};
  std::array<Text, kMaxPlugins> ids{};
  std::array<Text, kMaxPlugins> entries{};
  std::array<File, kMaxAuthenticatedInventoryFiles> files{};
  std::array<InventoryFileView, kMaxAuthenticatedInventoryFiles> views{};
  char names[kMaxAuthenticatedInventoryFiles][PluginPackageVerifier::kMaxNameBytes + 1]{};
  char id[kInventoryIdCapacity]{}, version[kInventoryVersionCapacity]{};
  AuthenticatedPluginInventoryView view{};
};

SignedPluginInventory::SignedPluginInventory(AssetCatalog::TrustAnchor anchor, AssetCatalog::Channel channel,
                                             AssetCatalog::SequenceStore& sequences, const char* catalogUrl,
                                             const char* packageBaseUrl)
    : anchor_(anchor),
      channel_(channel),
      sequences_(sequences),
      catalogUrl_(catalogUrl),
      packageBaseUrl_(packageBaseUrl) {}

SignedPluginInventory::~SignedPluginInventory() = default;

InventoryLookup SignedPluginInventory::load(std::unique_ptr<const char[]> payload, size_t bytes, Text envelope,
                                            Text actualCatalogUrl) {
  snapshot_.reset();
  status_ = InventoryLookup::Untrusted;
  if (!payload || !bytes || bytes > AssetCatalog::MAX_SIGNED_PAYLOAD_BYTES || !anchor_.keyId || !catalogUrl_ ||
      !packageBaseUrl_ || actualCatalogUrl != catalogUrl_)
    return status_;
  const Text base(packageBaseUrl_);
  const Text catalog(catalogUrl_);
  const auto host = origin(catalog);
  if (host.empty() || origin(base) != host || base.size() <= host.size() + 2 || base.back() != '/' ||
      !relativePath(base.substr(host.size() + 1, base.size() - host.size() - 2)) ||
      catalog.substr(0, base.size()) != base || !relativePath(catalog.substr(base.size())))
    return status_;

  Envelope metadata;
  if (!readEnvelope(envelope, anchor_.keyId, metadata)) return status_;
  SequenceSnapshot accepted;
  const auto ledger = sequences_.load(channel_, accepted);
  if (ledger != SequenceStatus::Empty && ledger != SequenceStatus::Ok) return status_ = InventoryLookup::Unavailable;
  const Text body(payload.get(), bytes);
  uint8_t digest[32];
  if (!hashPayload(body, digest) || std::memcmp(digest, metadata.digest, sizeof(digest))) return status_;

  uint8_t signedDigest[32];
  {
    auto verifier =
        std::unique_ptr<AssetCatalog::AuthenticatedParser>(new (std::nothrow) AssetCatalog::AuthenticatedParser({}));
    if (!verifier) return status_ = InventoryLookup::Unavailable;
    const auto* equalDigest = metadata.sequence == accepted.sequence ? accepted.signedDigest : nullptr;
    if (verifier->beginSignedPayload(anchor_, metadata.sequence, accepted.sequence, equalDigest, metadata.signature,
                                     metadata.signatureBytes) != AuthenticationResult::READY ||
        !verifier->feed(body.data(), body.size()) || verifier->finish() != AuthenticationResult::OK)
      return status_;
    std::memcpy(signedDigest, verifier->signedMessageDigest(), sizeof(signedDigest));
  }
  auto snapshot = std::unique_ptr<Snapshot>(new (std::nothrow) Snapshot);
  if (!snapshot) return status_ = InventoryLookup::Unavailable;
  Json json(body);
  constexpr const char* keys[] = {"schema", "channel", "plugins"};
  if (!json.object(keys,
                   [&](size_t field) {
                     if (field == 2) {
                       return json.array(kMaxPlugins, true, [&](size_t index) {
                         const auto entry = json.remaining();
                         Plugin plugin;
                         if (!readPlugin(json, plugin, {}, {}, snapshot->files.data())) return false;
                         for (size_t prior = 0; prior < index; ++prior)
                           if (snapshot->ids[prior] == plugin.id) return false;
                         snapshot->ids[index] = plugin.id;
                         snapshot->entries[index] = entry.substr(0, entry.size() - json.remaining().size());
                         return true;
                       });
                     }
                     Text value;
                     return json.string(value) && value == (field == 0 ? "nooir.plugin.inventory.v1"
                                                            : channel_ == AssetCatalog::Channel::Stable ? "stable"
                                                                                                        : "rc");
                   }) ||
      !json.done())
    return status_;

  snapshot->payload = std::move(payload);
  snapshot->payloadSize = bytes;
  snapshot->envelope = metadata;
  std::memcpy(snapshot->signedDigest, signedDigest, sizeof(signedDigest));
  snapshot_ = std::move(snapshot);
  return status_ = InventoryLookup::Verified;
}

InventoryLookup SignedPluginInventory::resolve(const char* id, const char* deviceId, const char* firmwareId,
                                               const AuthenticatedPluginInventoryView*& output) {
  output = nullptr;
  if (!snapshot_) return status_;
  auto& snapshot = *snapshot_;
  snapshot.view = {};
  if (!id || !*id || !deviceId || !*deviceId || !firmwareId || !*firmwareId) return InventoryLookup::Incompatible;
  SequenceSnapshot accepted;
  const auto ledger = sequences_.load(channel_, accepted);
  if (ledger != SequenceStatus::Ok && ledger != SequenceStatus::Empty) return InventoryLookup::Unavailable;
  const auto sequence = snapshot.envelope.sequence;
  if (sequence < accepted.sequence ||
      (sequence == accepted.sequence && std::memcmp(snapshot.signedDigest, accepted.signedDigest, 32)))
    return InventoryLookup::Untrusted;

  for (size_t i = 0; i < kMaxPlugins && !snapshot.ids[i].empty(); ++i) {
    if (snapshot.ids[i] != id) continue;
    Json json(snapshot.entries[i]);
    Plugin plugin;
    if (!readPlugin(json, plugin, deviceId, firmwareId, snapshot.files.data())) return InventoryLookup::Untrusted;
    if (!plugin.compatible) return InventoryLookup::Incompatible;

    for (size_t index = 0; index < plugin.fileCount; ++index) {
      const auto& file = snapshot.files[index];
      copyToken(snapshot.names[index], file.name);
      snapshot.views[index] = {snapshot.names[index], file.bytes, file.digest};
    }
    copyToken(snapshot.id, plugin.id);
    copyToken(snapshot.version, plugin.version);
    snapshot.view = {
        snapshot.id, snapshot.version,         plugin.source,         catalogUrl_,      packageBaseUrl_,
        sequence,    snapshot.envelope.digest, snapshot.views.data(), plugin.fileCount, plugin.declaredCapabilities};
    output = &snapshot.view;
    return InventoryLookup::Verified;
  }
  return InventoryLookup::NotFound;
}

SequenceStatus SignedPluginInventory::commitPublishedSequence() {
  if (!snapshot_ || !snapshot_->view.fileCount) return SequenceStatus::InstallFailed;
  return sequences_.commit(channel_, snapshot_->envelope.sequence, snapshot_->signedDigest);
}

Text SignedPluginInventory::signedPayload() const {
  return snapshot_ ? Text(snapshot_->payload.get(), snapshot_->payloadSize) : Text{};
}

Text SignedPluginInventory::candidateId(size_t index) const {
  return snapshot_ && index < snapshot_->ids.size() ? snapshot_->ids[index] : Text{};
}

Text SignedPluginInventory::relativeFilePath(size_t index) const {
  return snapshot_ && index < snapshot_->view.fileCount ? snapshot_->files[index].path : Text{};
}

}  // namespace PluginHubOffline
