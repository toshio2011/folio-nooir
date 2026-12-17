#pragma once

#include <fstream>
#include <string>

#include "FixtureInstallCounters.h"
#include "LanguageCache.h"

class I18n {
 public:
  template <typename Callback>
  language_cache::Result validateSource(const char* path, const char*, const char*, const char*, void* context,
                                        Callback shouldContinue) {
    if (!path || !shouldContinue(context)) return language_cache::Result::InvalidSource;
    std::ifstream input(path, std::ios::binary);
    return input.good() && input.peek() != std::ifstream::traits_type::eof() ? language_cache::Result::Ok
                                                                             : language_cache::Result::InvalidSource;
  }
  language_cache::Result prepare(const char* path, language_cache::Installed& installed) {
    if (!path) return language_cache::Result::InvalidSource;
    std::ifstream input(path, std::ios::binary);
    if (!input.good()) return language_cache::Result::InvalidSource;
    ++schema2_fixture::languageInstalls;
    installed.generation = 1;
    return language_cache::Result::Ok;
  }
};

inline I18n I18N;
