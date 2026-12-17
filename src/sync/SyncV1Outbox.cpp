#include "SyncV1Outbox.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>

#include "SyncFiles.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

namespace SyncV1Outbox {
namespace {
constexpr uint8_t kVersion = 1;
constexpr size_t kMaxAudienceBytes = 256;
constexpr char kChangesSchema[] = "nooir.sync.changes.v1";
constexpr char kAckSchema[] = "nooir.sync.ack.v1";

class Digest {
 public:
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  Digest() {
    mbedtls_sha256_init(&state_);
    valid_ = mbedtls_sha256_starts(&state_, 0) == 0;
  }
  ~Digest() { mbedtls_sha256_free(&state_); }
  bool add(const void* bytes, size_t size) {
    return valid_ && mbedtls_sha256_update(&state_, static_cast<const uint8_t*>(bytes), size) == 0;
  }
  bool finish(uint8_t* digest) { return valid_ && mbedtls_sha256_finish(&state_, digest) == 0; }

 private:
  mbedtls_sha256_context state_{};
  bool valid_ = false;
#else
  Digest() : valid_(state_ && EVP_DigestInit_ex(state_, EVP_sha256(), nullptr) == 1) {}
  ~Digest() { EVP_MD_CTX_free(state_); }
  bool add(const void* bytes, size_t size) { return valid_ && EVP_DigestUpdate(state_, bytes, size) == 1; }
  bool finish(uint8_t* digest) { return valid_ && EVP_DigestFinal_ex(state_, digest, nullptr) == 1; }

 private:
  EVP_MD_CTX* state_ = EVP_MD_CTX_new();
  bool valid_;
#endif
};

template <size_t N>
std::string hex(const std::array<uint8_t, N>& bytes) {
  constexpr char digits[] = "0123456789abcdef";
  std::string text(N * 2, '0');
  for (size_t i = 0; i < N; ++i) {
    text[i * 2] = digits[bytes[i] >> 4];
    text[i * 2 + 1] = digits[bytes[i] & 15];
  }
  return text;
}

template <size_t N>
bool readHex(JsonVariantConst value, std::array<uint8_t, N>& bytes) {
  const auto token = value.as<JsonString>();
  if (token.isNull() || token.size() != N * 2) return false;
  const auto get = [](char c) {
    if (c >= '0' && c <= '9') return c - '0';
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
  };
  for (size_t i = 0; i < N; ++i) {
    const int hi = get(token.c_str()[2 * i]);
    const int lo = get(token.c_str()[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    bytes[i] = static_cast<uint8_t>((hi << 4) | lo);
  }
  return true;
}

bool readDecimal(JsonVariantConst field, uint64_t& value) {
  const auto text = field.as<JsonString>();
  if (text.isNull() || text.size() == 0 || (text.size() > 1 && *text.c_str() == '0')) return false;
  value = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text.c_str()[i];
    if (c < '0' || c > '9' || value > (std::numeric_limits<uint64_t>::max() - (c - '0')) / 10) return false;
    value = value * 10 + (c - '0');
  }
  return true;
}

const char* entityName(EntityKind kind) {
  switch (kind) {
    case EntityKind::Progress:
      return "progress";
    case EntityKind::Annotation:
      return "annotation";
    case EntityKind::Folder:
      return "folder";
    case EntityKind::ReadingSession:
      return "reading_session";
  }
  return "";
}

const char* mutationName(Mutation mutation) {
  switch (mutation) {
    case Mutation::Upsert:
      return "upsert";
    case Mutation::Tombstone:
      return "tombstone";
    case Mutation::Append:
      return "append";
  }
  return "";
}

class JsonInput {
 public:
  explicit JsonInput(std::string_view text) : remaining_(text) {}
  int read() {
    if (remaining_.empty()) return -1;
    const auto c = static_cast<unsigned char>(remaining_.front());
    remaining_.remove_prefix(1);
    return c;
  }
  size_t readBytes(char* bytes, size_t length) {
    const size_t count = std::min(length, remaining_.size());
    std::memcpy(bytes, remaining_.data(), count);
    remaining_.remove_prefix(count);
    return count;
  }
  bool exhausted(bool allowWhitespace) const {
    return remaining_.empty() || (allowWhitespace && remaining_.find_first_not_of(" \n\r\t") == std::string_view::npos);
  }

 private:
  std::string_view remaining_;
};

bool readObject(std::string_view text, JsonDocument& document, bool allowWhitespace = false) {
  JsonInput input(text);
  return !deserializeJson(document, input, DeserializationOption::NestingLimit(12)) && document.is<JsonObject>() &&
         input.exhausted(allowWhitespace);
}

bool readAck(std::string_view json, const Batch& batch, BatchAck& ack) {
  JsonDocument document;
  if (!readObject(json, document, true)) return false;
  if (document.size() != 5 || document["schema"] != kAckSchema || !readHex(document["requestId"], ack.requestId) ||
      !readHex(document["requestSha256"], ack.requestBodySha256) || !readDecimal(document["cursor"], ack.cursor))
    return false;
  auto results = document["results"].as<JsonArrayConst>();
  if (results.isNull() || results.size() != batch.changeCount) return false;
  ack.ackCount = 0;
  for (auto row : results) {
    auto& outcome = ack.acknowledgements[ack.ackCount];
    if (!readHex(row["operationId"], outcome.operationId) ||
        !sameId(outcome.operationId, batch.changes[ack.ackCount].operationId) ||
        !readDecimal(row["entityRevision"], outcome.entityRevision))
      return false;
    auto status = row["status"];
    if (status == "applied")
      outcome.result = Ack::Applied;
    else if (status == "replayed")
      outcome.result = Ack::Replayed;
    else if (status == "conflict")
      outcome.result = Ack::Conflict;
    else if (status == "rejected")
      outcome.result = Ack::Rejected;
    else
      return false;
    const bool issue = outcome.result == Ack::Conflict || outcome.result == Ack::Rejected;
    if (issue && (!row["code"].is<const char*>() || row["code"].as<JsonString>().size() == 0)) return false;
    const size_t allowed = issue ? 4 + row["current"].is<JsonObjectConst>() : 3;
    if (row.size() != allowed) return false;
    ++ack.ackCount;
  }
  return validateAcknowledgement(batch, ack) == Validation::Ok;
}

bool writeChange(SyncFiles::Writer& writer, const Change& change) {
  return writer.pod(change.operationId) && writer.pod(change.entity) && writer.pod(change.mutation) &&
         writer.pod(change.entityIdLength) && writer.write(change.entityId, change.entityIdLength) &&
         writer.pod(change.baseRevision);
}

bool readChange(SyncFiles::Reader& reader, Change& change) {
  if (!reader.pod(change.operationId) || !reader.pod(change.entity) || !reader.pod(change.mutation) ||
      !reader.pod(change.entityIdLength) || change.entityIdLength > kMaxEntityIdBytes ||
      !reader.read(change.entityId, change.entityIdLength) || !reader.pod(change.baseRevision))
    return false;
  change.entityId[change.entityIdLength] = '\0';
  return true;
}

Result readHeader(SyncFiles::Reader& reader, Batch& batch, const Identity& identity) {
  bool missing = false;
  if (reader.open(&missing) == SyncFiles::Reader::Source::None) return missing ? Result::Empty : Result::StorageError;
  uint8_t version = 0;
  if (!reader.pod(version) || version != kVersion || !reader.pod(batch.changeCount)) return Result::StorageError;
  if (!batch.changeCount) return reader.atEnd() ? Result::Empty : Result::StorageError;
  if (batch.changeCount > kMaxChangesPerBatch || !reader.pod(batch.requestId) || !reader.pod(batch.sinceCursor) ||
      !reader.pod(batch.deviceIdLength) || batch.deviceIdLength > kMaxDeviceIdBytes ||
      !reader.read(batch.deviceId, batch.deviceIdLength))
    return Result::StorageError;
  batch.deviceId[batch.deviceIdLength] = '\0';
  std::string audience;
  if (!reader.string16(audience, kMaxAudienceBytes)) return Result::StorageError;
  if (identity.deviceId != batch.deviceId || identity.audience.empty() || identity.audience != audience)
    return Result::Invalid;
  batch.hasRequestBodyDigest = true;
  for (size_t i = 0; i < batch.changeCount; ++i)
    if (!readChange(reader, batch.changes[i])) return Result::StorageError;
  return validateBatch(batch) ? Result::Ready : Result::StorageError;
}

// Length-prefixed chunks let the writer serialize a 64 KiB body without
// keeping it in RAM or seeking back to replace CRC-covered length fields.
bool scanBody(SyncFiles::Reader& reader, Batch& batch, size_t& bodyBytes, std::string* response) {
  size_t bytes = 0;
  Digest digest;
  auto scratch = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[512]);
  if (!scratch) return false;
  while (true) {
    uint16_t chunk = 0;
    if (!reader.pod(chunk) || chunk > kMaxBodyBytes - bytes) return false;
    if (!chunk) break;
    bytes += chunk;
    while (chunk) {
      const size_t count = std::min<size_t>(chunk, 512);
      if (!reader.read(scratch.get(), count) || !digest.add(scratch.get(), count)) return false;
      chunk -= count;
    }
  }
  uint16_t ackBytes = 0;
  if (!bytes || !digest.finish(batch.requestBodySha256.data()) || !reader.pod(ackBytes) || ackBytes > kMaxResponseBytes)
    return false;
  if (response) {
    response->resize(ackBytes);
    if (ackBytes && !reader.read(response->data(), ackBytes)) return false;
  } else if (ackBytes && !reader.seek(reader.offset() + ackBytes)) {
    return false;
  }
  bodyBytes = bytes;
  return reader.atEnd();
}

}  // namespace

bool matchesSha256(std::string_view bytes, std::string_view expectedHex) {
  std::array<uint8_t, kDigestBytes> digest{};
  Digest sha;
  return expectedHex.size() == kDigestBytes * 2 && sha.add(bytes.data(), bytes.size()) && sha.finish(digest.data()) &&
         hex(digest) == expectedHex;
}

Result Journal::prepare(const Identity& identity, const Batch& batch, const Payload& payloads) const {
  auto existing = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  if (!existing || !payloads || identity.audience.empty() || identity.audience.size() > kMaxAudienceBytes)
    return Result::Invalid;
  SyncFiles::Reader reader(path_);
  const auto status = readHeader(reader, *existing, identity);
  if (status != Result::Empty) return status == Result::Ready ? Result::Pending : status;
  reader.close();
  // The outgoing digest belongs to the serialized bytes. Use the same typed
  // validation now, then derive the actual replay digest when reading them.
  *existing = batch;
  existing->hasRequestBodyDigest = true;
  if (!validateBatch(*existing) || identity.deviceId != batch.deviceId) return Result::Invalid;

  SyncFiles::Writer writer(path_);
  if (!writer.open() || !writer.pod(kVersion) || !writer.pod(batch.changeCount) || !writer.pod(batch.requestId) ||
      !writer.pod(batch.sinceCursor) || !writer.pod(batch.deviceIdLength) ||
      !writer.write(batch.deviceId, batch.deviceIdLength) || !writer.string16(std::string(identity.audience)))
    return Result::StorageError;
  for (size_t i = 0; i < batch.changeCount; ++i)
    if (!writeChange(writer, batch.changes[i])) return Result::StorageError;

  size_t bodySize = 0;
  const auto emit = [&](std::string_view text) {
    if (text.empty() || text.size() > UINT16_MAX || text.size() > kMaxBodyBytes - bodySize) return false;
    bodySize += text.size();
    return writer.pod(static_cast<uint16_t>(text.size())) && writer.write(text.data(), text.size());
  };
  const std::string header = std::string("{\"schema\":\"") + kChangesSchema + "\",\"requestId\":\"" +
                             hex(batch.requestId) + "\",\"deviceId\":\"" + batch.deviceId + "\",\"sinceCursor\":\"" +
                             std::to_string(batch.sinceCursor) + "\",\"changes\":[";
  if (!emit(header)) return Result::StorageError;
  for (size_t i = 0; i < batch.changeCount; ++i) {
    const auto& change = batch.changes[i];
    const auto payload = payloads(i);
    if (payload.empty() || payload.size() > kMaxPayloadBytes || payload.front() != '{' || payload.back() != '}')
      return Result::Invalid;
    {
      JsonDocument object;
      if (!readObject(payload, object)) return Result::Invalid;
    }
    std::array<uint8_t, kDigestBytes> payloadDigest;
    Digest digest;
    if (!digest.add(payload.data(), payload.size()) || !digest.finish(payloadDigest.data())) return Result::Invalid;
    const std::string metadata = std::string(i ? ",{\"operationId\":\"" : "{\"operationId\":\"") +
                                 hex(change.operationId) + "\",\"entity\":\"" + entityName(change.entity) +
                                 "\",\"mutation\":\"" + mutationName(change.mutation) + "\",\"entityId\":\"" +
                                 change.entityId + "\",\"baseRevision\":\"" + std::to_string(change.baseRevision) +
                                 "\",\"payloadSha256\":\"" + hex(payloadDigest) + "\",\"payload\":";
    if (!emit(metadata) || !emit(payload) || !emit("}")) return Result::StorageError;
  }
  return emit("]}") && writer.pod(uint16_t{0}) && writer.pod(uint16_t{0}) && writer.commit() ? Result::Ready
                                                                                             : Result::StorageError;
}

Result Journal::exchange(const Identity& identity, const Transport& send) const {
  auto batch = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  auto ack = std::unique_ptr<BatchAck>(new (std::nothrow) BatchAck);
  if (!batch || !ack || !send) return Result::Invalid;
  SyncFiles::Reader reader(path_);
  const auto status = readHeader(reader, *batch, identity);
  if (status != Result::Ready) return status;
  const auto bodyOffset = reader.offset();
  size_t bodyBytes = 0;
  std::string response;
  if (!scanBody(reader, *batch, bodyBytes, &response)) return Result::StorageError;
  if (!response.empty()) return readAck(response, *batch, *ack) ? Result::Recorded : Result::StorageError;
  if (!reader.seek(bodyOffset)) return Result::StorageError;

  size_t remaining = bodyBytes;
  uint16_t chunk = 0;
  const auto read = [&](uint8_t* output, size_t count) {
    if (count > remaining) return false;
    while (count) {
      if (!chunk && (!reader.pod(chunk) || !chunk)) return false;
      const size_t take = std::min<size_t>(count, chunk);
      if (!reader.read(output, take)) return false;
      output += take;
      count -= take;
      chunk -= take;
      remaining -= take;
    }
    return true;
  };
  bool oversized = false;
  const auto receive = [&](const uint8_t* bytes, size_t length) {
    if (length > kMaxResponseBytes - response.size()) {
      oversized = true;
      return false;
    }
    response.append(reinterpret_cast<const char*>(bytes), length);
    return true;
  };
  if (!send(bodyBytes, read, receive) || oversized || remaining) return Result::NetworkError;
  if (!readAck(response, *batch, *ack)) return Result::Invalid;

  // Copy the versioned record including the unchanged body. Do not expose or
  // retire results until the acknowledgment and both identities are durable.
  const auto end = reader.offset();
  if (!reader.seek(0)) return Result::StorageError;
  SyncFiles::Writer writer(path_);
  if (!writer.open()) return Result::StorageError;
  auto scratch = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[512]);
  if (!scratch) return Result::StorageError;
  uint32_t left = end;
  while (left) {
    const size_t count = std::min<size_t>(left, 512);
    if (!reader.read(scratch.get(), count) || !writer.write(scratch.get(), count)) return Result::StorageError;
    left -= count;
  }
  reader.close();
  return writer.pod(uint16_t{0}) && writer.string16(response) && writer.commit() ? Result::Recorded
                                                                                 : Result::StorageError;
}

Result Journal::readRequest(const Identity& identity, const WriteResponse& output) const {
  if (!output) return Result::Invalid;
  auto batch = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  auto scratch = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[512]);
  if (!batch || !scratch) return Result::StorageError;
  SyncFiles::Reader reader(path_);
  const auto status = readHeader(reader, *batch, identity);
  if (status != Result::Ready) return status;
  const auto bodyOffset = reader.offset();
  size_t total = 0;
  if (!scanBody(reader, *batch, total, nullptr) || !reader.seek(bodyOffset)) return Result::StorageError;
  while (total) {
    uint16_t chunk = 0;
    if (!reader.pod(chunk) || !chunk || chunk > total) return Result::StorageError;
    total -= chunk;
    while (chunk) {
      const size_t count = std::min<size_t>(chunk, 512);
      if (!reader.read(scratch.get(), count) || !output(scratch.get(), count)) return Result::StorageError;
      chunk -= count;
    }
  }
  return Result::Ready;
}

Result Journal::results(const Identity& identity, Batch& batch, BatchAck& ack, std::string& response) const {
  response.clear();
  SyncFiles::Reader reader(path_);
  const auto status = readHeader(reader, batch, identity);
  if (status != Result::Ready) return status;
  size_t bodyBytes = 0;
  if (!scanBody(reader, batch, bodyBytes, &response)) return Result::StorageError;
  if (response.empty()) return Result::Pending;
  return readAck(response, batch, ack) ? Result::Recorded : Result::StorageError;
}

Result Journal::retire(const Identity& identity, const BatchAck& consumed) const {
  auto batch = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  auto ack = std::unique_ptr<BatchAck>(new (std::nothrow) BatchAck);
  std::string response;
  if (!batch || !ack) return Result::StorageError;
  const auto status = results(identity, *batch, *ack, response);
  if (status != Result::Recorded) return status;
  if (!sameId(consumed.requestId, ack->requestId) || consumed.requestBodySha256 != ack->requestBodySha256)
    return Result::Invalid;
  SyncFiles::Writer writer(path_);
  return writer.open() && writer.pod(kVersion) && writer.pod(uint8_t{0}) && writer.commit() ? Result::Empty
                                                                                            : Result::StorageError;
}
}  // namespace SyncV1Outbox
