#pragma once

#include <string>

class KOReaderDocumentId {
 public:
  static std::string calculate(const std::string&) { return "0123456789abcdef0123456789abcdef"; }
  static std::string calculateFromFilename(const std::string&) { return "abcdef0123456789abcdef0123456789"; }
};
