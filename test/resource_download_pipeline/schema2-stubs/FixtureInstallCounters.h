#pragma once
namespace schema2_fixture {
inline unsigned fontFamilyCommits = 0;
inline unsigned languageInstalls = 0;
inline unsigned hyphenationInstalls = 0;
inline unsigned dictionaryInstalls = 0;
inline int failPartRenameAfter = -1;
inline int partRenameCount = 0;
inline bool* cancelDuringNativeValidation = nullptr;
inline void reset() {
  fontFamilyCommits = 0;
  languageInstalls = 0;
  hyphenationInstalls = 0;
  dictionaryInstalls = 0;
  failPartRenameAfter = -1;
  partRenameCount = 0;
  cancelDuringNativeValidation = nullptr;
}
}  // namespace schema2_fixture
