#pragma once

#include "SyncV1Pairing.h"

namespace SyncV1Enrollment {
struct Profile {
  SyncV1Pairing::Device device;
  const char* origin;
  const char* host;
  const char* accountId;
  const char* keyId;
  bool (*sign)(std::string_view, std::string&);
};

// The owner-controlled profile supplies an already enrolled protected signer.
// The stock build has no profile. SD, URLs typed into the UI and LAN
// discovery cannot add a trust anchor.
const Profile* profile();
bool connect();
void disconnect();
const SyncV1Https::Session* session();
}  // namespace SyncV1Enrollment
