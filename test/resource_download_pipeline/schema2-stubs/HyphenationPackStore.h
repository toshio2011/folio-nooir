#pragma once

#include <fstream>

#include "FixtureInstallCounters.h"

namespace hyphenation_pack {
enum class Result : unsigned char { Ok, Unchanged, InvalidSource };
}
class HyphenationPackStore {
 public:
  template <typename Callback>
  static hyphenation_pack::Result validateSource(const char* path, const char*, void* context,
                                                 Callback shouldContinue) {
    if (!path || !shouldContinue(context)) return hyphenation_pack::Result::InvalidSource;
    std::ifstream input(path, std::ios::binary);
    return input.good() && input.peek() != std::ifstream::traits_type::eof() ? hyphenation_pack::Result::Ok
                                                                             : hyphenation_pack::Result::InvalidSource;
  }
  static hyphenation_pack::Result installSource(const char* path, const char*) {
    std::ifstream input(path, std::ios::binary);
    if (!input.good()) return hyphenation_pack::Result::InvalidSource;
    ++schema2_fixture::hyphenationInstalls;
    return hyphenation_pack::Result::Ok;
  }
};
