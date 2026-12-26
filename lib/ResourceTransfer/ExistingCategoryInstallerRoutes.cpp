#include <HalStorage.h>
#include <HyphenationPackStore.h>
#include <I18n.h>
#include <LanguageCache.h>
#include <util/HalStarDictPackageInstaller.h>

#include <cstring>

#include "AuthenticatedResourceInstall.h"

namespace VerifiedResourceInstall {
namespace {
bool continueInstall(void* context) {
  const auto* routes = static_cast<const ExistingCategoryInstallerRoutes*>(context);
  return routes && routes->shouldContinue();
}
bool dictionaryProgress(void* context, uint64_t, uint64_t) { return continueInstall(context); }
bool catalogKindMatches(const AssetCatalog::Kind catalogKind, const ResourceDownload::Kind downloadKind) {
  switch (catalogKind) {
    case AssetCatalog::Kind::Translation:
      return downloadKind == ResourceDownload::Kind::Language;
    case AssetCatalog::Kind::Hyphenation:
      return downloadKind == ResourceDownload::Kind::Hyphenation;
    case AssetCatalog::Kind::BitmapFont:
      return downloadKind == ResourceDownload::Kind::BitmapFont;
    case AssetCatalog::Kind::NativeFont:
      return downloadKind == ResourceDownload::Kind::NativeFont;
    case AssetCatalog::Kind::Dictionary:
      return downloadKind == ResourceDownload::Kind::Dictionary;
  }
  return false;
}
}  // namespace

bool ExistingCategoryInstallerRoutes::install(const ResourceDownload::Kind kind, const char* id, const char* version,
                                              const char* stagedPath) {
  if (!catalog_ || !entry_ || !id || !version || !stagedPath || !*stagedPath ||
      !catalogKindMatches(catalog_->kind, kind) || std::strcmp(entry_->code, id) ||
      std::strcmp(entry_->version, version))
    return false;

  switch (kind) {
    case ResourceDownload::Kind::Language: {
      if (I18N.validateSource(stagedPath, id, catalog_->source, catalog_->keyset, this, continueInstall) !=
          language_cache::Result::Ok)
        return false;
      language_cache::Installed installed{};
      const auto result = I18N.prepare(stagedPath, installed);
      if (result != language_cache::Result::Ok && result != language_cache::Result::Unchanged) return false;
      languageGeneration_ = installed.generation;
      return languageGeneration_ != 0;
    }
    case ResourceDownload::Kind::Hyphenation: {
      if (HyphenationPackStore::validateSource(stagedPath, id, this, continueInstall) != hyphenation_pack::Result::Ok)
        return false;
      const auto result = HyphenationPackStore::installSource(stagedPath, id);
      return result == hyphenation_pack::Result::Ok || result == hyphenation_pack::Result::Unchanged;
    }
    case ResourceDownload::Kind::Dictionary:
      if (std::strcmp(entry_->assetFormat, "stardict-zip-v1")) return false;
      return StarDictZipPackage::installFromSd(HalStorage::getInstance(), stagedPath, id, dictionaryProgress, this) ==
             StarDictZipPackage::Result::Installed;
    case ResourceDownload::Kind::BitmapFont:
      return false;
    case ResourceDownload::Kind::NativeFont:
      // Native faces must publish as a complete four-style family through
      // publishSelectedNativeFamily; a per-face pipeline install is unsafe.
      return false;
  }
  return false;
}
}  // namespace VerifiedResourceInstall
