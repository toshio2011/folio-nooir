#include <ArduinoJson.h>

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
  if (argc != 3) return 1;
  constexpr SyncV1Pairing::Device device{"dev", "fixture", "dev-x4", "1.6.8-dev", "x4"};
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

  constexpr Identity identity{"dev-x4", "https://localhost/fixture"};
  const Journal journal("/.crosspoint/relay-fixture-outbox");
  Batch batch{};
  batch.requestId[0] = 0x42;
  batch.deviceIdLength = 6;
  std::strcpy(batch.deviceId, "dev-x4");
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
  return applied && snapshot == SyncV1Snapshot::Result::Applied ? 0 : 6;
}
