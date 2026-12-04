#include "LanguageRegistry.h"

#include <algorithm>
#include <array>
#include <cstring>

#include "HyphenationCommon.h"
#include "generated/hyph-de.trie.h"
#include "generated/hyph-en.trie.h"
#include "generated/hyph-es.trie.h"
#include "generated/hyph-fi.trie.h"
#include "generated/hyph-fr.trie.h"
#include "generated/hyph-it.trie.h"
#include "generated/hyph-pl.trie.h"
#include "generated/hyph-ru.trie.h"
#include "generated/hyph-sv.trie.h"
#include "generated/hyph-uk.trie.h"

namespace {
LanguageHyphenator englishHyphenator(en_patterns, isLatinLetter, toLowerLatin, 3, 3);
LanguageHyphenator frenchHyphenator(fr_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator germanHyphenator(de_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator russianHyphenator(ru_patterns, isCyrillicLetter, toLowerCyrillic);
LanguageHyphenator spanishHyphenator(es_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator italianHyphenator(it_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator swedishHyphenator(sv_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator ukrainianHyphenator(uk_patterns, isCyrillicLetter, toLowerCyrillic);
LanguageHyphenator polishHyphenator(pl_patterns, isLatinLetter, toLowerLatin);
LanguageHyphenator finnishHyphenator(fi_patterns, isLatinLetter, toLowerLatin);
using EntryArray = std::array<LanguageEntry, 10>;
const EntryArray& entries() {
  static const EntryArray values = {{{"english", "en", &englishHyphenator},
                                     {"french", "fr", &frenchHyphenator},
                                     {"german", "de", &germanHyphenator},
                                     {"russian", "ru", &russianHyphenator},
                                     {"spanish", "es", &spanishHyphenator},
                                     {"italian", "it", &italianHyphenator},
                                     {"polish", "pl", &polishHyphenator},
                                     {"swedish", "sv", &swedishHyphenator},
                                     {"ukrainian", "uk", &ukrainianHyphenator},
                                     {"finnish", "fi", &finnishHyphenator}}};
  return values;
}
const LanguageEntry portugueseEntry{"portuguese", "pt", nullptr};
ExternalHyphenationLookup externalLookup = nullptr;
SerializedHyphenationPatterns externalPatterns{0, nullptr, 0};
LanguageHyphenator externalHyphenator(externalPatterns, isLatinLetter, toLowerLatin);
bool isPrimaryTag(const char* code) {
  return code && code[0] >= 'a' && code[0] <= 'z' && code[1] >= 'a' && code[1] <= 'z' && !code[2];
}
uint32_t toLowerExternal(uint32_t cp) { return isCyrillicLetter(cp) ? toLowerCyrillic(cp) : toLowerLatin(cp); }
}  // namespace

void setExternalHyphenationLookup(ExternalHyphenationLookup lookup) { externalLookup = lookup; }

const LanguageEntry* findLanguageEntry(const char* primaryTag) {
  if (!primaryTag) return nullptr;
  if (!std::strcmp(primaryTag, portugueseEntry.primaryTag)) return &portugueseEntry;
  for (const auto& entry : entries())
    if (!std::strcmp(primaryTag, entry.primaryTag)) return &entry;
  return nullptr;
}

const LanguageHyphenator* getLanguageHyphenatorForPrimaryTag(const std::string& primaryTag) {
  const auto* entry = findLanguageEntry(primaryTag.c_str());
  if (!isPrimaryTag(primaryTag.c_str()) || primaryTag.size() != 2) return nullptr;
  if (entry && entry->hyphenator) return entry->hyphenator;
  ExternalHyphenationPatterns found{};
  if (!externalLookup || !externalLookup(primaryTag.c_str(), found)) return nullptr;
  externalPatterns = found.patterns;
  const bool cyrillic = primaryTag == "ru" || primaryTag == "uk";
  externalHyphenator.configure(!entry     ? isAlphabetic
                               : cyrillic ? isCyrillicLetter
                                          : isLatinLetter,
                               !entry     ? toLowerExternal
                               : cyrillic ? toLowerCyrillic
                                          : toLowerLatin);
  return &externalHyphenator;
}

uint32_t getLanguagePatternIdentity(const char* primaryTag) {
  const auto* entry = findLanguageEntry(primaryTag);
  if (!isPrimaryTag(primaryTag)) return 0;
  if (entry && entry->hyphenator) return 1;
  ExternalHyphenationPatterns found{};
  return externalLookup && externalLookup(primaryTag, found) ? found.identity : 0;
}

LanguageEntryView getLanguageEntries() {
  const auto& allEntries = entries();
  return LanguageEntryView{allEntries.data(), allEntries.size()};
}
