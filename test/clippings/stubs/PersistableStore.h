#pragma once

#include <ArduinoJson.h>
#include <HalStorage.h>

class PersistableStoreBase {
 public:
  static bool writeDocToFile(const char* path, const JsonDocument& document) {
    std::string output;
    serializeJson(document, output);
    return Storage.writeFile(path, String(output));
  }
  static bool readDocFromFile(const char* path, JsonDocument& document) {
    const String text = Storage.readFile(path);
    if (text.length() == 0) return false;
    return !deserializeJson(document, text.c_str());
  }
};
