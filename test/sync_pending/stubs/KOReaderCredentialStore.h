#pragma once

#include <cstdint>
#include <string>

enum class DocumentMatchMethod : uint8_t { BINARY = 0, FILENAME = 1 };

// Just what the sync stores read: the account identity and What to Sync toggles.
struct TestCredentialStore {
  bool credentials = true;
  bool stats = true;
  bool clippings = true;
  bool crossPoint = true;
  DocumentMatchMethod matchMethod = DocumentMatchMethod::BINARY;
  std::string baseUrl = "https://sync.example";
  std::string username = "reader";
  bool hasCredentials() const { return credentials; }
  bool getSyncStats() const { return stats; }
  bool getSyncClippings() const { return clippings; }
  bool usesCrossPointSyncServer() const { return crossPoint; }
  DocumentMatchMethod getMatchMethod() const { return matchMethod; }
  std::string getBaseUrl() const { return baseUrl; }
  const std::string& getUsername() const { return username; }
};
inline TestCredentialStore KOREADER_STORE;
