#include "LanguageCache.h"

#include "I18nKeys.h"
#include "I18nStrings.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace language_cache;

#ifndef NOOIR_LANGUAGE_PACK_DIR
#error "NOOIR_LANGUAGE_PACK_DIR must point at generated external language packs"
#endif

namespace {
struct Source {
  std::string bytes;
  size_t offset = 0;

  static int read(void* context, void* destination, size_t capacity) {
    auto& source = *static_cast<Source*>(context);
    if (source.offset == source.bytes.size()) return 0;
    const size_t count = std::min(capacity, source.bytes.size() - source.offset);
    std::memcpy(destination, source.bytes.data() + source.offset, count);
    source.offset += count;
    return static_cast<int>(count);
  }

  Input input() {
    offset = 0;
    return {this, read, nullptr};
  }
};

Key keyAt(size_t index) {
  const auto& item = TRANSLATION_KEYS[index];
  return {item.keyHash, item.englishHash, item.name, item.id, item.formatted};
}

const char* englishAt(uint16_t index) {
  return i18n_strings::STRINGS_EN_DATA + i18n_strings::OFFSETS_EN[index];
}

Schema compiledSchema() {
  return {static_cast<size_t>(StrId::_COUNT), keyAt, englishAt};
}

std::string readFile(const std::filesystem::path& path) {
  std::ifstream input(path, std::ios::binary);
  if (!input) {
    std::fprintf(stderr, "cannot open generated language pack: %s\n", path.string().c_str());
    std::exit(1);
  }
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
}  // namespace

int main() {
  static_assert(isLanguageBuiltIn(Language::EN));
  static_assert(!isLanguageBuiltIn(Language::FR));

  const std::filesystem::path directory = NOOIR_LANGUAGE_PACK_DIR;
  const Schema schema = compiledSchema();
  size_t count = 0;
  for (const auto& entry : std::filesystem::directory_iterator(directory)) {
    if (!entry.is_regular_file() || entry.path().extension() != ".yaml") continue;
    const std::string filename = entry.path().stem().string();
    std::string expectedCode = filename;
    std::transform(expectedCode.begin(), expectedCode.end(), expectedCode.begin(),
                   [](unsigned char value) { return static_cast<char>(std::toupper(value)); });

    Source source{readFile(entry.path())};
    Metadata metadata;
    const ValidationOptions options{expectedCode.c_str(), i18n_strings::SOURCE_SHA256,
                                    i18n_strings::KEYSET_SHA256, nullptr, nullptr};
    const Result result = validate(source.input(), schema, metadata, options);
    if (result != Result::Ok) {
      std::fprintf(stderr, "%s failed production validation: %s\n", entry.path().string().c_str(),
                   resultName(result));
      return 1;
    }
    if (std::strcmp(metadata.code, expectedCode.c_str()) != 0 || !metadata.name[0]) {
      std::fprintf(stderr, "%s has inconsistent language metadata\n", entry.path().string().c_str());
      return 1;
    }
    ++count;
  }

  const size_t expectedCount = static_cast<size_t>(getLanguageCount()) - 1;
  if (count != expectedCount) {
    std::fprintf(stderr, "validated %zu language packs; expected %zu\n", count, expectedCount);
    return 1;
  }

  Source corrupt{"_language_code: \"FR\"\n_language_name: \"Français\"\nSTR_SETTINGS_TITLE: [broken\n"};
  Metadata metadata;
  const ValidationOptions french{"FR", i18n_strings::SOURCE_SHA256, i18n_strings::KEYSET_SHA256, nullptr,
                                 nullptr};
  if (validate(corrupt.input(), schema, metadata, french) == Result::Ok) {
    std::fprintf(stderr, "corrupt language resource unexpectedly passed validation\n");
    return 1;
  }

  std::printf("Production LanguageCache validated %zu external packs; English is the only built-in fallback\n",
              count);
  return 0;
}
