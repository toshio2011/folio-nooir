#include "ResourceDownloadPipeline.h"

#include <cstring>

namespace ResourceDownload {
namespace {
bool validToken(const char* value, size_t maximum, bool version) {
  if (!value || !*value) return false;
  size_t length = 0;
  for (; value[length]; ++length) {
    if (length >= maximum) return false;
    const char c = value[length];
    const bool lower = c >= 'a' && c <= 'z';
    const bool upper = version && c >= 'A' && c <= 'Z';
    const bool digit = c >= '0' && c <= '9';
    const bool punctuation = c == '-' || (version && (c == '_' || c == '.' || c == '+'));
    const bool allowed = lower || upper || digit || punctuation;
    if (!allowed) return false;
  }
  return true;
}

bool validSha256(const char* value) {
  if (!value || std::strlen(value) != 64) return false;
  for (size_t i = 0; i < 64; ++i) {
    const char c = value[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

bool equalAscii(const char* left, const char* right) {
  if (!left || !right) return false;
  for (size_t i = 0; i < 65; ++i) {
    const unsigned char a = static_cast<unsigned char>(left[i]);
    const unsigned char b = static_cast<unsigned char>(right[i]);
    if (a != b) return false;
    if (a == 0) return true;
  }
  return false;
}
}  // namespace

uint32_t Pipeline::maxBytes(const Kind kind) {
  switch (kind) {
    case Kind::BitmapFont:
      return 4u * 1024u * 1024u;
    case Kind::NativeFont:
      return 8u * 1024u * 1024u;
    case Kind::Language:
      return 64u * 1024u;
    case Kind::Hyphenation:
      return 256u * 1024u;
    case Kind::Dictionary:
      return 128u * 1024u * 1024u;
  }
  return 0;
}

bool InstallerTable::set(const Kind kind, const Callback callback, void* context) {
  const auto index = static_cast<uint8_t>(kind);
  if (index >= 5 || !callback || routes_[index].callback) return false;
  routes_[index] = {callback, context};
  return true;
}

bool InstallerTable::install(const Kind kind, const char* id, const char* version, const char* stagedPath) {
  const auto index = static_cast<uint8_t>(kind);
  if (index >= 5 || !routes_[index].callback || !id || !version || !stagedPath || !*stagedPath) return false;
  return routes_[index].callback(routes_[index].context, id, version, stagedPath);
}

bool Pipeline::validRequest(const Request& request) {
  if (!validToken(request.id, 79, false) || !validToken(request.version, 40, true) || !validSha256(request.sha256) ||
      !request.url || !*request.url || std::strlen(request.url) > 240 || request.bytes == 0 ||
      request.bytes > maxBytes(request.kind) || !request.allowedHosts || request.allowedHostCount == 0 ||
      request.allowedHostCount > 8)
    return false;

  // URL parsing and exact host/redirect checks are enforced by the verified
  // HTTPS transport. Reject schemes or credentials here before it is called.
  if (std::strncmp(request.url, "https://", 8) != 0) return false;
  const char* authority = request.url + 8;
  if (!*authority || std::strchr(authority, '@')) return false;
  for (size_t i = 0; i < request.allowedHostCount; ++i) {
    if (!request.allowedHosts[i] || !*request.allowedHosts[i] || std::strchr(request.allowedHosts[i], '/') ||
        std::strchr(request.allowedHosts[i], '@'))
      return false;
  }
  return true;
}

bool Pipeline::onChunk(void* context, const uint8_t* bytes, const size_t length) {
  auto* state = static_cast<TransferState*>(context);
  if (!state || !state->pipeline || !state->request || (!bytes && length)) return false;
  if (state->cancel && *state->cancel) {
    state->canceled = true;
    return false;
  }
  if (length > state->request->bytes - state->received) {
    state->tooLarge = true;
    return false;
  }
  if (!state->pipeline->store_.write(bytes, length)) {
    state->storageError = true;
    return false;
  }
  if (!state->pipeline->digest_.update(bytes, length)) {
    state->digestError = true;
    return false;
  }
  state->received += length;
  return true;
}

Result Pipeline::removeStage(const char* path, const Result result) {
  return store_.remove(path) ? result : Result::CleanupError;
}

Result Pipeline::install(const Request& request, bool* cancel) { return installImpl(request, nullptr, cancel); }

Result Pipeline::installAuthorized(const Request& request, Authorizer& perCallAuthorizer, bool* cancel) {
  return installImpl(request, &perCallAuthorizer, cancel);
}

Result Pipeline::installImpl(const Request& request, Authorizer* perCallAuthorizer, bool* cancel) {
  const uint32_t categoryLimit = maxBytes(request.kind);
  if (categoryLimit == 0) return Result::InvalidMetadata;
  if (request.bytes > categoryLimit) return Result::UnsupportedSize;
  if (!validRequest(request)) return Result::InvalidMetadata;
  if (!authorizer_.authorize(request) || (perCallAuthorizer && !perCallAuthorizer->authorize(request)))
    return Result::Unauthorized;
  if (!store_.recoverIncomplete()) return Result::StorageError;
  if (cancel && *cancel) return Result::Canceled;
  if (!digest_.begin()) return Result::StorageError;

  char stagePath[192]{};
  if (!store_.begin(request.id, request.sha256, stagePath, sizeof(stagePath)) || !stagePath[0])
    return Result::StorageError;

  TransferState state{this, &request, cancel};
  const bool fetched = transport_.fetch(request, &Pipeline::onChunk, &state, cancel);
  if (!fetched) {
    Result failure = Result::NetworkError;
    if (state.canceled || (cancel && *cancel)) {
      failure = Result::Canceled;
    } else if (state.tooLarge) {
      failure = Result::SizeMismatch;
    } else if (state.storageError || state.digestError) {
      failure = Result::StorageError;
    }
    return removeStage(stagePath, failure);
  }
  if (cancel && *cancel) return removeStage(stagePath, Result::Canceled);
  if (state.received != request.bytes) return removeStage(stagePath, Result::SizeMismatch);
  if (!store_.finish()) return removeStage(stagePath, Result::StorageError);

  char actualSha256[65]{};
  if (!digest_.finish(actualSha256)) return removeStage(stagePath, Result::StorageError);
  if (!validSha256(actualSha256) || !equalAscii(actualSha256, request.sha256))
    return removeStage(stagePath, Result::DigestMismatch);
  if (cancel && *cancel) return removeStage(stagePath, Result::Canceled);

  const Result result = dispatcher_.install(request.kind, request.id, request.version, stagePath)
                            ? Result::Installed
                            : Result::InstallerRejected;
  return removeStage(stagePath, result);
}

}  // namespace ResourceDownload
