#pragma once

#include "EpubPublisherFontCatalog.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace epub_publisher_font_catalog {

inline constexpr size_t kMaxFontResourceBytes = 8u * 1024u * 1024u;
inline constexpr size_t kMaxFontResourceChunkBytes = 4096;

enum class ResourceStatus : uint8_t {
  Ok,
  Missing,
  InvalidFace,
  StaleGeneration,
  TooLarge,
  InvalidFont,
  IntegrityError,
  InvalidChunk,
  IoError,
  ConsumerStopped,
  Unsupported
};

struct ResourceInfo {
  uint32_t size = 0;
  uint32_t crc32 = 0;
  uint64_t generation = 0;
};

using ResourceChunkConsumer = bool (*)(void* context, const uint8_t* bytes, size_t size);
using ResourceStream = bool (*)(const void* context, std::string_view canonicalPath, ResourceChunkConsumer consume,
                                void* consumeContext);
using ResourceStat = bool (*)(const void* context, std::string_view canonicalPath, ResourceInfo& info);
using ResourceGeneration = uint64_t (*)(const void* context);
using ResourceBegin = bool (*)(void* context, const Face& face, const ResourceInfo& info);
using ResourceCommit = bool (*)(void* context);
using ResourceAbort = void (*)(void* context);

// Read-only adapter contract for the EPUB backend. Implementations stat one
// canonical publication path and stream it in bounded chunks; they never copy
// a complete font into a caller-owned buffer or expose archive write methods.
struct ResourceBackend {
  const void* context = nullptr;
  ResourceStat stat = nullptr;
  ResourceStream stream = nullptr;
  ResourceGeneration generation = nullptr;
};

// The sink must stage writes. It is committed only after size, sfnt signature,
// CRC32, and resource generation have all been checked. Every failure after a
// successful begin invokes abort, so a streamed native-font adapter never sees
// a partially validated publication resource as usable.
struct StagedResourceSink {
  void* context = nullptr;
  ResourceBegin begin = nullptr;
  ResourceChunkConsumer write = nullptr;
  ResourceCommit commit = nullptr;
  ResourceAbort abort = nullptr;
};

class ReadOnlyFontResourceProvider {
 public:
  ReadOnlyFontResourceProvider(const Catalog& catalog, ResourceBackend backend)
      : catalog_(catalog), backend_(backend) {}

  uint64_t generation() const { return backend_.generation ? backend_.generation(backend_.context) : 0; }

  // Resolve one computed CSS run to a transient catalog face and pass it
  // through the same bounded, generation-checked resource stream. The
  // selected FaceId is never persisted; callers persist only the stable
  // FamilyId preference and provide CSS weight/style for every run.
  ResourceStatus streamCssFace(FamilyId familyId, uint16_t cssWeight, uint8_t cssStyle, uint64_t expectedGeneration,
                               size_t maximumBytes, const StagedResourceSink& sink,
                               ResourceInfo* resultInfo = nullptr) const {
    uint8_t catalogStyle = 0;
    if (!catalogStyleFromCss(cssStyle, catalogStyle)) return ResourceStatus::InvalidFace;
    const Face* face = catalog_.selectFace(familyId, cssWeight, catalogStyle);
    if (!face) return ResourceStatus::InvalidFace;
    return stream(face->id, expectedGeneration, maximumBytes, sink, resultInfo);
  }

  ResourceStatus stream(FaceId faceId, uint64_t expectedGeneration, size_t maximumBytes,
                        const StagedResourceSink& sink, ResourceInfo* resultInfo = nullptr) const {
    if (!backend_.stat || !backend_.stream || !backend_.generation || !sink.begin || !sink.write || !sink.commit ||
        !sink.abort || maximumBytes == 0 || maximumBytes > kMaxFontResourceBytes) return ResourceStatus::Unsupported;
    const Face* face = catalog_.findFace(faceId);
    if (!face) return ResourceStatus::InvalidFace;
    if (generation() != expectedGeneration) return ResourceStatus::StaleGeneration;

    ResourceInfo info{};
    const std::string_view path = catalog_.resourcePath(*face);
    if (!isCanonicalFontPath(path, face->format)) return ResourceStatus::InvalidFace;
    if (!backend_.stat(backend_.context, path, info)) return ResourceStatus::Missing;
    if (info.generation != expectedGeneration || generation() != expectedGeneration)
      return ResourceStatus::StaleGeneration;
    if (info.size > maximumBytes || info.size > kMaxFontResourceBytes) return ResourceStatus::TooLarge;
    if (info.size < 12) return ResourceStatus::InvalidFont;
    if (!sink.begin(sink.context, *face, info)) return ResourceStatus::ConsumerStopped;

    StreamState state{*face, info, sink, backend_, expectedGeneration};
    if (!backend_.stream(backend_.context, path, consumeChunk, &state)) {
      const ResourceStatus status = state.status == ResourceStatus::Ok ? ResourceStatus::IoError : state.status;
      sink.abort(sink.context);
      return status;
    }
    if (state.status != ResourceStatus::Ok) {
      sink.abort(sink.context);
      return state.status;
    }
    if (state.byteCount != info.size || state.finalCrc32() != info.crc32) {
      sink.abort(sink.context);
      return ResourceStatus::IntegrityError;
    }
    if (generation() != expectedGeneration) {
      sink.abort(sink.context);
      return ResourceStatus::StaleGeneration;
    }
    if (!sink.commit(sink.context)) {
      sink.abort(sink.context);
      return ResourceStatus::ConsumerStopped;
    }
    if (resultInfo) *resultInfo = info;
    return ResourceStatus::Ok;
  }

 private:
  struct StreamState {
    const Face& face;
    ResourceInfo info;
    const StagedResourceSink& sink;
    ResourceBackend backend;
    uint64_t expectedGeneration;
    uint32_t crc = 0xffffffffu;
    size_t byteCount = 0;
    std::array<uint8_t, 4> signature{};
    size_t signatureBytes = 0;
    ResourceStatus status = ResourceStatus::Ok;

    uint32_t finalCrc32() const { return ~crc; }
  };

  static uint32_t crcByte(uint32_t crc, uint8_t byte) {
    crc ^= byte;
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    return crc;
  }

  static bool isCanonicalFontPath(std::string_view path, FontFormat format) {
    if (path.empty() || path.size() >= kResourcePathBytes || path.front() == '/' ||
        path.find('\\') != std::string_view::npos || path.find('\0') != std::string_view::npos) return false;
    size_t componentStart = 0;
    for (size_t index = 0; index <= path.size(); ++index) {
      if (index != path.size() && path[index] != '/') continue;
      const std::string_view component = path.substr(componentStart, index - componentStart);
      if (component.empty() || component == "." || component == "..") return false;
      for (char value : component)
        if (static_cast<unsigned char>(value) < 0x20 || value == 0x7f) return false;
      componentStart = index + 1;
    }
    const size_t dot = path.find_last_of('.');
    if (dot == std::string_view::npos) return false;
    const std::string_view extension = path.substr(dot);
    const std::string_view expected = format == FontFormat::TrueType ? ".ttf" : ".otf";
    if (extension.size() != expected.size()) return false;
    for (size_t index = 0; index < extension.size(); ++index) {
      char left = extension[index];
      char right = expected[index];
      if (left >= 'A' && left <= 'Z') left = static_cast<char>(left + ('a' - 'A'));
      if (left != right) return false;
    }
    return true;
  }

  static bool validSignature(const Face& face, const uint8_t* bytes) {
    constexpr uint8_t kSfnt[] = {0x00, 0x01, 0x00, 0x00};
    constexpr uint8_t kTrue[] = {'t', 'r', 'u', 'e'};
    constexpr uint8_t kOtto[] = {'O', 'T', 'T', 'O'};
    const auto equal = [bytes](const uint8_t* expected, size_t length) {
      for (size_t index = 0; index < length; ++index)
        if (bytes[index] != expected[index]) return false;
      return true;
    };
    if (face.format == FontFormat::TrueType)
      return equal(kSfnt, sizeof(kSfnt)) || equal(kTrue, sizeof(kTrue));
    return equal(kSfnt, sizeof(kSfnt)) || equal(kOtto, sizeof(kOtto));
  }

  static bool consumeChunk(void* context, const uint8_t* bytes, size_t size) {
    auto& state = *static_cast<StreamState*>(context);
    if (state.backend.generation(state.backend.context) != state.expectedGeneration) {
      state.status = ResourceStatus::StaleGeneration;
      return false;
    }
    if (!bytes || size == 0 || size > kMaxFontResourceChunkBytes) {
      state.status = ResourceStatus::InvalidChunk;
      return false;
    }
    if (state.byteCount > state.info.size || size > state.info.size - state.byteCount) {
      state.status = ResourceStatus::IntegrityError;
      return false;
    }

    const size_t chunkOffset = state.byteCount;
    for (size_t index = 0; index < size; ++index) {
      state.crc = crcByte(state.crc, bytes[index]);
      if (state.signatureBytes < state.signature.size())
        state.signature[state.signatureBytes++] = bytes[index];
    }
    state.byteCount += size;

    if (chunkOffset < state.signature.size()) {
      if (state.signatureBytes < state.signature.size()) return true;
      if (!validSignature(state.face, state.signature.data())) {
        state.status = ResourceStatus::InvalidFont;
        return false;
      }
      if (!state.sink.write(state.sink.context, state.signature.data(), state.signature.size())) {
        state.status = ResourceStatus::ConsumerStopped;
        return false;
      }
      const size_t headerEndInChunk = state.signature.size() - chunkOffset;
      if (size > headerEndInChunk &&
          !state.sink.write(state.sink.context, bytes + headerEndInChunk, size - headerEndInChunk)) {
        state.status = ResourceStatus::ConsumerStopped;
        return false;
      }
      return true;
    }

    if (!state.sink.write(state.sink.context, bytes, size)) {
      state.status = ResourceStatus::ConsumerStopped;
      return false;
    }
    return true;
  }

  const Catalog& catalog_;
  ResourceBackend backend_;
};

}  // namespace epub_publisher_font_catalog
