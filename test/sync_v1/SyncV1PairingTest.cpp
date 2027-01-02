#include <ArduinoJson.h>
#include <gtest/gtest.h>

#include "SyncV1Pairing.h"

namespace {
using namespace SyncV1Pairing;
constexpr char kOrigin[] = "https://relay.example";
constexpr char kKey[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
constexpr char kChallenge[] = "abcdefghijklmnopqrstuvwxyz012345";
constexpr char kNonce[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopq";
constexpr char kBearer[] = "Bearer abcdefghijklmnopqrstuvwxyz0123456789";
// Website's current authenticated fixture carries a human-readable model with
// a space; the signed identity still remains bounded ASCII and canonical.
constexpr Device kDevice{"dev", "fixture", "dev-x4", "1.6.8-dev", "X4 fixture"};

TEST(SyncV1PairingTest, UsesWebsiteProofAndRejectsSessionWithoutScope) {
  bool allowPush = true;
  bool allowFileGrants = false;
  bool allowPluginActions = false;
  int requests = 0;
  const auto exchange = [&](std::string_view path, std::string_view input, unsigned status, std::string& response,
                            std::string& authorization) {
    ++requests;
    if (path == FolioNooirSyncV1::Route::kPairChallenges) {
      EXPECT_EQ(input, "{}");
      EXPECT_EQ(status, 200u);
      JsonDocument challenge;
      challenge["challengeId"] = kChallenge;
      challenge["nonce"] = kNonce;
      challenge["expiresAt"] = 2000;
      serializeJson(challenge, response);
      return true;
    }
    EXPECT_EQ(path, FolioNooirSyncV1::Route::kPairSessions);
    EXPECT_EQ(status, 201u);
    JsonDocument request;
    EXPECT_FALSE(deserializeJson(request, input.data(), input.size()));
    EXPECT_EQ(request["challengeId"].as<std::string>(), kChallenge);
    EXPECT_EQ(request["signature"].as<std::string>(), "derived-proof");
    JsonDocument result;
    result["schema"] = "nooir-device-session/1";
    result["apiVersion"] = "1";
    result["origin"] = kOrigin;
    result["identity"] = request["identity"];
    result["proof"]["challengeId"] = kChallenge;
    result["proof"]["keyId"] = kKey;
    result["proof"]["signature"] = "derived-proof";
    result["authorization"]["expiresAt"] = 3000;
    result["authorization"]["sessionId"] = kChallenge;
    auto grant = result["authorization"]["capabilities"].to<JsonArray>().add<JsonObject>();
    grant["name"] = allowPush ? "sync.push" : "device.read";
    grant["version"] = 1;
    if (allowFileGrants) {
      auto fileGrant = result["authorization"]["capabilities"].add<JsonObject>();
      fileGrant["name"] = "files.grants";
      fileGrant["version"] = 1;
    }
    if (allowPluginActions) {
      auto pluginActions = result["authorization"]["capabilities"].as<JsonArray>();
      auto pluginGrant = pluginActions.add<JsonObject>();
      pluginGrant["name"] = "plugins.actions";
      pluginGrant["version"] = 1;
    }
    serializeJson(result, response);
    authorization = kBearer;
    return true;
  };
  const auto signer = [](std::string_view canonical, std::string& signature) {
    const std::string expected =
        std::string(R"({"challengeId":")") + kChallenge +
        R"(","identity":{"boardRevision":"dev","buildId":"fixture","deviceId":"dev-x4","family":"folio-nooir",)"
        R"("firmwareVersion":"1.6.8-dev","model":"X4 fixture"},"keyId":")" +
        kKey + R"(","nonce":")" + kNonce + R"(","origin":"https://relay.example","schema":"nooir-pairing-proof/1"})";
    EXPECT_EQ(canonical, expected);
    signature = "derived-proof";
    return true;
  };
  const auto clock = [] { return uint64_t{1000}; };
  SyncV1Https::Session session;
  ASSERT_TRUE(pair(kDevice, kOrigin, "relay.example", "fixture-account", kKey, clock, signer, exchange, session));
  EXPECT_EQ(requests, 2);
  EXPECT_EQ(session.bearer, kBearer + 7);
  EXPECT_EQ(session.expiresAtMs, 3000u);
  allowFileGrants = true;
  ASSERT_TRUE(pair(kDevice, kOrigin, "relay.example", "fixture-account", kKey, clock, signer, exchange, session));
  EXPECT_TRUE(session.mayReceiveFileGrants);
  allowPluginActions = true;
  ASSERT_TRUE(pair(kDevice, kOrigin, "relay.example", "fixture-account", kKey, clock, signer, exchange, session));
  EXPECT_TRUE(session.mayManagePlugins);
  allowPluginActions = false;
  allowFileGrants = false;
  allowPush = false;
  EXPECT_FALSE(pair(kDevice, kOrigin, "relay.example", "fixture-account", kKey, clock, signer, exchange, session));
  EXPECT_TRUE(session.bearer.empty());
  EXPECT_FALSE(pair(kDevice, "http://relay.example", "relay.example", "fixture-account", kKey, clock, signer, exchange,
                    session));
  EXPECT_EQ(requests, 8);
}
}  // namespace
