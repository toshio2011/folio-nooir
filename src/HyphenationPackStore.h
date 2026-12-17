#pragma once

#include "../lib/Epub/Epub/hyphenation/LanguageRegistry.h"
#include "../lib/HyphenationPack/HyphenationPack.h"

namespace HyphenationPackStore {
constexpr char DIRECTORY[] = "/.crossink/hyphenation";
bool begin();
bool lookup(const char* code, ExternalHyphenationPatterns& out);
bool isInstalled(const char* code);
bool hasSource(const char* code);
struct LocalPack {
  char code[3];
  bool hasSource;
  bool installed;
};
size_t listLocalPacks(LocalPack* out, size_t capacity);
// Verifies an SD source and available inactive-bank capacity without writing flash.
hyphenation_pack::Result validateSource(const char* path, const char* code, void* context = nullptr,
                                        bool (*continueWork)(void*) = nullptr);
hyphenation_pack::Result install(const char* code);
// Install a previously validated staged source through the same atomic bank
// publisher used by the manual SD installer.
hyphenation_pack::Result installSource(const char* path, const char* code);
hyphenation_pack::Result remove(const char* code);
}  // namespace HyphenationPackStore
