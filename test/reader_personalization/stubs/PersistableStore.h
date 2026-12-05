#pragma once

#include <ArduinoJson.h>
#include <HalStorage.h>

#include <string>

class PersistableStoreBase {
 public:
  static bool readDocFromFile(const char* path, JsonDocument& document) {
    std::string contents;
    if (!Storage.readFile(path, contents)) return false;
    return deserializeJson(document, contents) == DeserializationError::Ok;
  }
  static bool writeDocToFile(const char* path, const JsonDocument& document) {
    std::string contents;
    serializeJson(document, contents);
    return Storage.writeFile(path, contents);
  }
};
