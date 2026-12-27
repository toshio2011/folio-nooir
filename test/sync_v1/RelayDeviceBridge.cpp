#include <ArduinoJson.h>
#include <openssl/sha.h>

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

#include "SyncV1Outbox.h"
#include "SyncV1Pairing.h"
#include "SyncV1Snapshot.h"

namespace {
bool exchange(JsonDocument& request, JsonDocument& answer) {
  serializeJson(request, std::cout);
  std::cout << std::endl;
  std::string line;
  return std::getline(std::cin, line) && !deserializeJson(answer, line);
}
constexpr char kOrigin[] = "https://localhost";
}  // namespace

// The Node driver forwards these calls to its ephemeral HTTPS fixture. The
// private fixture key stays with the signer, separate from the device bridge.
int main(int argc, char** argv) {
  using namespace SyncV1Outbox;
  if (argc != 3 && argc != 8) return 1;
  const SyncV1Pairing::Device device = argc == 8 ? SyncV1Pairing::Device{argv[4], argv[5], argv[3], argv[6], argv[7]}
                                                 : SyncV1Pairing::Device{"dev", "fixture", "dev-x4", "1.6.8-dev", "x4"};
  SyncV1Https::Session session;
  const auto sign = [](std::string_view proof, std::string& signature) {
    JsonDocument command, answer;
    command["type"] = "sign";
    command["proof"] = std::string(proof);
    if (!exchange(command, answer)) return false;
    signature = answer["signature"].as<std::string>();
    return !signature.empty();
  };
  const auto post = [](std::string_view path, std::string_view body, unsigned expected, std::string& response,
                       std::string& authorization) {
    JsonDocument command, answer;
    command["type"] = "request";
    command["path"] = std::string(path);
    command["body"] = std::string(body);
    if (!exchange(command, answer) || answer["status"].as<unsigned>() != expected) return false;
    response = answer["body"].as<std::string>();
    authorization = answer["authorization"].as<std::string>();
    return true;
  };
  const auto clock = [&] { return static_cast<uint64_t>(std::strtoull(argv[2], nullptr, 10)); };
  if (!SyncV1Pairing::pair(device, kOrigin, "localhost", "fixture", argv[1], clock, sign, post, session) ||
      !session.mayPush || !session.mayPull || !session.mayReadFiles || !session.mayWriteFiles)
    return 2;

  const Identity identity{device.deviceId, "https://localhost/fixture"};
  const Journal journal("/.crosspoint/relay-fixture-outbox");
  Batch batch{};
  batch.requestId[0] = 0x42;
  batch.deviceIdLength = static_cast<uint8_t>(std::strlen(device.deviceId));
  std::strcpy(batch.deviceId, device.deviceId);
  batch.changeCount = 1;
  auto& edit = batch.changes[0];
  edit.operationId[0] = 0x43;
  edit.entityIdLength = 10;
  std::strcpy(edit.entityId, "test-epub1");
  if (journal.prepare(identity, batch, [](size_t) { return "{\"percent\":44}"; }) != Result::Ready) return 3;
  if (journal.exchange(identity, [&](size_t size, const ReadBody& read, const WriteResponse& write) {
        std::string body(size, '\0');
        if (!read(reinterpret_cast<uint8_t*>(body.data()), size)) return false;
        JsonDocument command, answer;
        command["type"] = "request";
        command["path"] = Route::kSyncChanges;
        command["body"] = body;
        command["authorization"] = "Bearer " + session.bearer;
        command["contentType"] = "application/vnd.nooir.sync.v1+json";
        if (!exchange(command, answer) || answer["status"].as<unsigned>() != 200) return false;
        const auto response = answer["body"].as<std::string>();
        return write(reinterpret_cast<const uint8_t*>(response.data()), response.size());
      }) != Result::Recorded)
    return 4;

  BatchAck receipt;
  std::string response;
  if (journal.results(identity, batch, receipt, response) != Result::Recorded ||
      receipt.acknowledgements[0].result != Ack::Applied)
    return 5;
  // This test starts with an empty relay and receives exactly the event it sent.
  bool applied = false;
  auto snapshot = SyncV1Snapshot::syncPage(
      "/.crosspoint/relay-fixture-cursor", identity,
      [&](uint64_t cursor, const WriteResponse& write) {
        JsonDocument command, answer;
        command["type"] = "request";
        command["path"] = std::string(Route::kSyncSnapshot) + "?cursor=" + std::to_string(cursor) + "&limit=1";
        command["authorization"] = "Bearer " + session.bearer;
        if (!exchange(command, answer) || answer["status"].as<unsigned>() != 200) return false;
        const auto body = answer["body"].as<std::string>();
        return write(reinterpret_cast<const uint8_t*>(body.data()), body.size());
      },
      [&](const SyncV1Snapshot::Event& event) {
        applied = event.id == "test-epub1" && event.payload["percent"].as<unsigned>() == 44;
        return applied;
      });
  if (!applied || snapshot != SyncV1Snapshot::Result::Applied) return 6;

  if (argc == 8) {
    static constexpr char fileId[] = "native-font-interop-probe";
    static constexpr char fileBytes[] = "firmware-cpp-authenticated-file-payload";
    uint8_t digestBytes[SHA256_DIGEST_LENGTH]{};
    SHA256(reinterpret_cast<const uint8_t*>(fileBytes), sizeof(fileBytes) - 1, digestBytes);
    static constexpr char hex[] = "0123456789abcdef";
    char digest[SHA256_DIGEST_LENGTH * 2 + 1]{};
    for (size_t index = 0; index < sizeof(digestBytes); ++index) {
      digest[index * 2] = hex[digestBytes[index] >> 4];
      digest[index * 2 + 1] = hex[digestBytes[index] & 0x0f];
    }

    JsonDocument putCommand, putAnswer;
    putCommand["type"] = "request";
    putCommand["method"] = "PUT";
    putCommand["path"] = std::string("/api/v1/files?id=") + fileId;
    putCommand["authorization"] = "Bearer " + session.bearer;
    putCommand["contentType"] = "application/octet-stream";
    putCommand["sha256"] = digest;
    putCommand["body"] = std::string(fileBytes, sizeof(fileBytes) - 1);
    if (!exchange(putCommand, putAnswer) || putAnswer["status"].as<unsigned>() != 200) return 7;
    JsonDocument acknowledgement;
    if (deserializeJson(acknowledgement, putAnswer["body"].as<std::string>()) ||
        acknowledgement["schema"] != "nooir.files.ack.v1" || acknowledgement["id"] != fileId ||
        acknowledgement["bytes"] != std::to_string(sizeof(fileBytes) - 1) || acknowledgement["sha256"] != digest)
      return 8;

    JsonDocument getCommand, getAnswer;
    getCommand["type"] = "request";
    getCommand["method"] = "GET";
    getCommand["path"] = std::string("/api/v1/files?id=") + fileId;
    getCommand["authorization"] = "Bearer " + session.bearer;
    if (!exchange(getCommand, getAnswer) || getAnswer["status"].as<unsigned>() != 200 ||
        getAnswer["body"].as<std::string>() != std::string(fileBytes, sizeof(fileBytes) - 1))
      return 9;

    JsonDocument deniedCommand, deniedAnswer;
    deniedCommand["type"] = "request";
    deniedCommand["method"] = "GET";
    deniedCommand["path"] = std::string("/api/v1/files?id=") + fileId;
    if (!exchange(deniedCommand, deniedAnswer) || deniedAnswer["status"].as<unsigned>() != 401) return 10;
  }
  return 0;
}
