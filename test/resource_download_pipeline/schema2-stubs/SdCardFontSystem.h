#pragma once
#include <string>

class SdCardFontRegistry {
 public:
  static const char* findFamilyRoot(const char*) { return nullptr; }
  static const char* defaultWriteRoot() { return "/tmp/nooir-schema2-fonts"; }
};

class SdCardFontSystem {
 public:
  SdCardFontRegistry& registry() { return registry_; }
  void markRegistryDirty() {}
  void releaseReaderCaches() {}
  void releaseInterfaceFontCaches() {}
  void releaseInterfaceFontGlyphCaches() {}

 private:
  SdCardFontRegistry registry_;
};

inline SdCardFontSystem sdFontSystem;
