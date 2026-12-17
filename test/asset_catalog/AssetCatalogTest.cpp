#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

#include "AssetCatalog.h"
#include "ResourcePackageAdapter.h"
#include "ResourcePackageBridge.h"

namespace {
using namespace AssetCatalog;
const std::string hash(64, 'a');
const std::string oldHash(64, 'b');
const std::string revision(40, 'c');
bool supported(const char*, void*) { return true; }
Options translationOptions() {
  Options result;
  result.expectedKind = Kind::Translation;
  result.expectedSource = hash.c_str();
  result.expectedKeyset = oldHash.c_str();
  result.supportedTranslation = supported;
  return result;
}
std::string entry(const std::string& code = "fr", bool translation = false) {
  return "{\"code\":\"" + code + "\",\"bytes\":1,\"sha256\":\"" + hash + "\"" +
         (translation ? ",\"name\":\"French\"" : "") + "}";
}
std::string catalog(const std::string& entries = entry(), bool translation = false) {
  return "{\"schema\":1,\"kind\":\"" + std::string(translation ? "translation" : "hyphenation") +
         "\",\"channel\":\"stable\",\"revision\":\"" + revision +
         "\",\"format\":1,\"requires\":0,\"notices\":\"notices.json\",\"sources\":\"sources.json\"" +
         (translation ? ",\"source\":\"" + hash + "\",\"keyset\":\"" + oldHash + "\"" : "") + ",\"entries\":[" +
         entries + "]}";
}
std::string extendedEntry(const std::string& code, const std::string& format, uint32_t bytes,
                          const std::string& extra = "") {
  return "{\"code\":\"" + code + "\",\"name\":\"" + code + " package\",\"version\":\"1.2.3\",\"assetFormat\":\"" +
         format + "\",\"license\":\"OFL-1.1\",\"devices\":1" + extra + ",\"bytes\":" + std::to_string(bytes) +
         ",\"sha256\":\"" + hash + "\"}";
}
std::string extendedCatalog(const char* kind, const std::string& entries, bool translation = false) {
  return "{\"schema\":2,\"kind\":\"" + std::string(kind) + "\",\"channel\":\"stable\",\"revision\":\"" + revision +
         "\",\"format\":1,\"requires\":0,\"notices\":\"notices.json\",\"sources\":\"sources.json\","
         "\"firmware\":\"1.6.8-dev\"" +
         (translation ? ",\"source\":\"" + hash + "\",\"keyset\":\"" + oldHash + "\"" : "") + ",\"entries\":[" +
         entries + "]}";
}
std::string replace(std::string input, const std::string& from, const std::string& to) {
  const auto found = input.find(from);
  EXPECT_NE(found, std::string::npos);
  if (found != std::string::npos) input.replace(found, from.size(), to);
  return input;
}
bool parse(const std::string& input, const Options& options = {}, size_t chunk = 1) {
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, options);
  for (size_t i = 0; i < input.size(); i += chunk) {
    if (!parser.feed(input.data() + i, std::min(chunk, input.size() - i))) return false;
  }
  return parser.finish();
}
std::string fixture(const char* name) {
  std::ifstream file(std::string(ASSET_FIXTURE_DIR) + "/" + name);
  return std::string(std::istreambuf_iterator<char>(file), {});
}

TEST(AssetCatalog, SignedSchemaV2CoversEveryBridgeTypeAndBuildsCompatiblePlans) {
  const struct {
    Kind kind;
    const char* wireKind;
    const char* format;
    uint32_t bytes;
    const char* fontFields;
    const char* extension;
  } cases[] = {
      {Kind::Hyphenation, "hyphenation", "cphyph-v1", 1200, "", "cphyph"},
      {Kind::Translation, "language", "yaml-v1", 64000, "", "yaml"},
      {Kind::BitmapFont, "bitmap-font", "cpfont-v4", 2 * 1024 * 1024, ",\"pointSize\":16,\"styleMask\":15", "cpfont"},
      {Kind::NativeFont, "native-font", "ttf", 7 * 1024 * 1024,
       ",\"minPointSize\":8,\"maxPointSize\":22,\"styleMask\":15", "ttf"},
      {Kind::Dictionary, "dictionary", "stardict-zip-v1", MAX_ASSET_BYTES, "", "zip"},
  };
  for (const auto& item : cases) {
    Options options;
    options.expectedKind = item.kind;
    options.schema = 2;
    options.expectedFirmware = "1.6.8-dev";
    options.deviceMask = DEVICE_X3;
    if (item.kind == Kind::Translation) {
      options.expectedSource = hash.c_str();
      options.expectedKeyset = oldHash.c_str();
      options.supportedTranslation = supported;
    }
    const char* code = item.kind == Kind::Hyphenation ? "fr" : "sample";
    const std::string json = extendedCatalog(
        item.wireKind, extendedEntry(code, item.format, item.bytes, item.fontFields), item.kind == Kind::Translation);
    auto output = std::make_unique<Catalog>();
    Parser parser(*output, options);
    for (size_t offset = 0; offset < json.size(); offset += 7)
      ASSERT_TRUE(parser.feed(json.data() + offset, std::min<size_t>(7, json.size() - offset))) << item.wireKind;
    ASSERT_TRUE(parser.finish()) << item.wireKind << ": " << (parser.error() ? parser.error() : "");
    ASSERT_EQ(output->count, 1u);
    EXPECT_EQ(output->schema, 2);
    EXPECT_TRUE(compatible(*output, output->entries[0], "1.6.8-dev", DEVICE_X3));
    EXPECT_FALSE(compatible(*output, output->entries[0], "1.6.8-dev", DEVICE_PICCO));

    char path[ResourcePackageBridge::MAX_PATH_BYTES + 1]{};
    ASSERT_TRUE(immutableAssetPath(*output, output->entries[0], path, sizeof(path)));
    EXPECT_EQ(std::string(path), std::string(item.wireKind) + "/" + code + "/1.2.3/" + hash + "." + item.extension);
    ResourcePackageBridge::Plan plan{};
    EXPECT_EQ(makeResourcePackagePlan(*output, output->entries[0], "x3", "1.6.8-dev", plan),
              ResourcePackageBridge::Result::OK);
    EXPECT_STREQ(plan.assetPath, path);
    EXPECT_STREQ(plan.format, item.format);
    EXPECT_STREQ(plan.license, "OFL-1.1");
    EXPECT_STREQ(plan.releaseTag, (std::string("resources-stable-") + revision).c_str());
    char assetUrl[256]{};
    ASSERT_TRUE(ResourcePackageBridge::buildReleaseAssetUrl(plan, assetUrl, sizeof(assetUrl)));
    EXPECT_STREQ(assetUrl,
                 (std::string("https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-") +
                  revision + "/" + hash + "." + item.extension)
                     .c_str());
    EXPECT_EQ(makeResourcePackagePlan(*output, output->entries[0], "picco", "1.6.8-dev", plan),
              ResourcePackageBridge::Result::INCOMPATIBLE_TARGET);
  }
}

TEST(AssetCatalog, BitmapFamiliesSelectExactCompatiblePointSizes) {
  Options options;
  options.expectedKind = Kind::BitmapFont;
  options.schema = 2;
  options.expectedFirmware = "1.6.8-dev";
  options.deviceMask = DEVICE_X3;
  const std::string family = extendedEntry("LexendDeca", "cpfont-v4", 2048, ",\"pointSize\":14,\"styleMask\":15") +
                             "," + extendedEntry("LexendDeca", "cpfont-v4", 3072, ",\"pointSize\":18,\"styleMask\":15");
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, options);
  const std::string json = extendedCatalog("bitmap-font", family);
  ASSERT_TRUE(parser.feed(json.data(), json.size()));
  ASSERT_TRUE(parser.finish()) << (parser.error() ? parser.error() : "");
  ASSERT_EQ(output->count, 2u);

  const uint8_t requested[] = {18, 14};
  const Entry* selected[2]{};
  size_t selectedCount = 99;
  EXPECT_EQ(selectBitmapFamilyEntries(*output, "LexendDeca", "1.2.3", requested, 2, "x3", "1.6.8-dev", selected, 2,
                                      selectedCount),
            ResourcePackageBridge::Result::OK);
  ASSERT_EQ(selectedCount, 2u);
  ASSERT_NE(selected[0], nullptr);
  ASSERT_NE(selected[1], nullptr);
  EXPECT_EQ(selected[0]->pointSize, 18);
  EXPECT_EQ(selected[1]->pointSize, 14);

  const uint8_t missing[] = {12};
  selectedCount = 99;
  EXPECT_EQ(selectBitmapFamilyEntries(*output, "LexendDeca", "1.2.3", missing, 1, "x3", "1.6.8-dev", selected, 2,
                                      selectedCount),
            ResourcePackageBridge::Result::INVALID_METADATA);
  EXPECT_EQ(selectedCount, 0u);

  const uint8_t duplicate[] = {14, 14};
  EXPECT_EQ(selectBitmapFamilyEntries(*output, "LexendDeca", "1.2.3", duplicate, 2, "x3", "1.6.8-dev", selected, 2,
                                      selectedCount),
            ResourcePackageBridge::Result::INVALID_METADATA);
  EXPECT_EQ(selectedCount, 0u);
}

TEST(AssetCatalog, BitmapFamilyRejectsDuplicateSizesAndMismatchedSiblings) {
  Options options;
  options.expectedKind = Kind::BitmapFont;
  options.schema = 2;
  options.expectedFirmware = "1.6.8-dev";
  options.deviceMask = DEVICE_X3;
  const auto size14 = extendedEntry("LexendDeca", "cpfont-v4", 2048, ",\"pointSize\":14,\"styleMask\":15");
  EXPECT_FALSE(parse(extendedCatalog("bitmap-font", size14 + "," + size14), options));
  const auto size18 = extendedEntry("LexendDeca", "cpfont-v4", 3072, ",\"pointSize\":18,\"styleMask\":7");
  EXPECT_FALSE(parse(extendedCatalog("bitmap-font", size14 + "," + size18), options));
  EXPECT_FALSE(parse(extendedCatalog("bitmap-font", size14 + "," +
                                                        extendedEntry("lexenddeca", "cpfont-v4", 3072,
                                                                      ",\"pointSize\":18,\"styleMask\":15")),
                     options));
}

TEST(AssetCatalog, SchemaV2RejectsWrongFormatAndFirmware) {
  Options options;
  options.expectedKind = Kind::Hyphenation;
  options.schema = 2;
  options.expectedFirmware = "1.6.8-dev";
  EXPECT_FALSE(parse(extendedCatalog("hyphenation", extendedEntry("fr", "cphyph", 1200)), options));
  options.expectedFirmware = "1.6.8";
  EXPECT_FALSE(parse(extendedCatalog("hyphenation", extendedEntry("fr", "cphyph-v1", 1200)), options));
}

TEST(AssetCatalog, SelectedAssetKeepsContractsAfterCatalogRelease) {
  auto full = std::make_unique<Catalog>();
  Selection selected;
  {
    Parser parser(*full, translationOptions());
    const auto json = catalog(entry("fr", true), true);
    ASSERT_TRUE(parser.feed(json.data(), json.size()));
    ASSERT_TRUE(parser.finish());
    static_cast<Metadata&>(selected) = *full;
    selected.entry = full->entries[0];
  }
  full.reset();
  EXPECT_EQ(selected.kind, Kind::Translation);
  EXPECT_EQ(selected.channel, Channel::Stable);
  EXPECT_STREQ(selected.source, hash.c_str());
  EXPECT_STREQ(selected.keyset, oldHash.c_str());
  EXPECT_STREQ(selected.entry.code, "fr");
  EXPECT_STREQ(selected.entry.name, "French");
  char path[MAX_CATALOG_PATH];
  ASSERT_TRUE(immutableAssetPath(selected, selected.entry, path, sizeof(path)));
  EXPECT_EQ(std::string(path), "snapshots/" + revision + "/translation/" + hash + ".yaml");
}

TEST(ResourcePackageBridge, ProducesBoundedPlanOnlyForExactCompatiblePackages) {
  using namespace ResourcePackageBridge;
  const char* devices[] = {"x3", "x4"};
  const char* firmware[] = {"1.6.8-dev"};
  WebsiteEntryView entry{};
  entry.category = "hyphenation";
  entry.id = "fi";
  entry.version = "1.0.0";
  entry.assetPath = "hyphenation/fi/1.0.0/fi.cphyph";
  entry.sha256 = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA";
  entry.format = "cphyph-v1";
  entry.bytes = 1200;
  entry.compatibleDeviceIds = devices;
  entry.compatibleDeviceCount = 2;
  entry.compatibleFirmware = firmware;
  entry.compatibleFirmwareCount = 1;
  const Target x3{"x3", "1.6.8-dev"};
  Plan plan{};
  ASSERT_EQ(makePlan(entry, x3, plan), Result::OK);
  EXPECT_EQ(plan.kind, ResourcePackageBridge::Kind::Hyphenation);
  EXPECT_STREQ(plan.id, "fi");
  EXPECT_STREQ(plan.version, "1.0.0");
  EXPECT_STREQ(plan.assetPath, "hyphenation/fi/1.0.0/fi.cphyph");
  EXPECT_STREQ(plan.sha256, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  EXPECT_EQ(plan.bytes, 1200u);

  const char* languageDevices[] = {"x4"};
  entry.category = "language";
  entry.id = "fi";
  entry.assetPath = "language/fi/1.0.0/fi.yaml";
  entry.format = "yaml-v1";
  entry.compatibleDeviceIds = languageDevices;
  entry.compatibleDeviceCount = 1;
  entry.bytes = 65000;
  ASSERT_EQ(makePlan(entry, Target{"x4", "1.6.8-dev"}, plan), Result::OK);
  EXPECT_EQ(plan.kind, ResourcePackageBridge::Kind::Language);
}

TEST(ResourcePackageBridge, PlansEveryCanonicalResourceTypeWithFormatAndSizeBounds) {
  using namespace ResourcePackageBridge;
  const char* devices[] = {"x3", "x4", "x4-pro", "x4-classic", "picco"};
  const char* firmware[] = {"1.6.8-dev"};
  WebsiteEntryView entry{};
  entry.id = "lexend-deca";
  entry.version = "1.0.0";
  entry.sha256 = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  entry.bytes = 1024;
  entry.compatibleDeviceIds = devices;
  entry.compatibleDeviceCount = 5;
  entry.compatibleFirmware = firmware;
  entry.compatibleFirmwareCount = 1;
  Plan plan{};

  entry.category = "bitmap-font";
  entry.format = "cpfont-v4";
  entry.assetPath = "bitmap-font/lexend-deca/1.0.0/LexendDeca_14.cpfont";
  entry.pointSize = 14;
  entry.styleMask = 0x0f;
  ASSERT_EQ(makePlan(entry, Target{"x3", "1.6.8-dev"}, plan), Result::OK);
  EXPECT_EQ(plan.kind, ResourcePackageBridge::Kind::BitmapFont);
  EXPECT_STREQ(plan.format, "cpfont-v4");
  EXPECT_EQ(plan.pointSize, 14);
  EXPECT_EQ(plan.styleMask, 0x0f);

  entry.category = "native-font";
  entry.format = "ttf";
  entry.assetPath = "native-font/lexend-deca/1.0.0/LexendDeca-Regular.ttf";
  entry.pointSize = 0;
  entry.minPointSize = 8;
  entry.maxPointSize = 22;
  ASSERT_EQ(makePlan(entry, Target{"picco", "1.6.8-dev"}, plan), Result::OK);
  EXPECT_EQ(plan.kind, ResourcePackageBridge::Kind::NativeFont);
  EXPECT_EQ(plan.minPointSize, 8);
  EXPECT_EQ(plan.maxPointSize, 22);

  entry.maxPointSize = 23;
  EXPECT_EQ(makePlan(entry, Target{"picco", "1.6.8-dev"}, plan), Result::INVALID_METADATA);
  entry.maxPointSize = 22;

  entry.category = "dictionary";
  entry.id = "en-basic";
  entry.format = "stardict-zip-v1";
  entry.assetPath = "dictionary/en-basic/1.0.0/en-basic.zip";
  entry.minPointSize = entry.maxPointSize = entry.styleMask = 0;
  entry.bytes = MAX_DICTIONARY_BYTES;
  ASSERT_EQ(makePlan(entry, Target{"x4-classic", "1.6.8-dev"}, plan), Result::OK);
  EXPECT_EQ(plan.kind, ResourcePackageBridge::Kind::Dictionary);
  EXPECT_EQ(plan.bytes, MAX_DICTIONARY_BYTES);

  entry.bytes = MAX_DICTIONARY_BYTES + 1u;
  EXPECT_EQ(makePlan(entry, Target{"x4-classic", "1.6.8-dev"}, plan), Result::INVALID_SIZE);
}

TEST(ResourcePackageBridge, RejectsUnsafeOrUnsupportedEntriesWithoutChangingOutput) {
  using namespace ResourcePackageBridge;
  const char* devices[] = {"x3", "x4"};
  const char* firmware[] = {"1.6.8-dev"};
  WebsiteEntryView entry{};
  entry.category = "language";
  entry.format = "yaml-v1";
  entry.id = "fr";
  entry.version = "1.0.0";
  entry.assetPath = "language/fr/1.0.0/fr.yaml";
  entry.sha256 = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  entry.bytes = 1024;
  entry.compatibleDeviceIds = devices;
  entry.compatibleDeviceCount = 2;
  entry.compatibleFirmware = firmware;
  entry.compatibleFirmwareCount = 1;
  const Target x4{"x4", "1.6.8-dev"};
  Plan plan{};
  std::strcpy(plan.id, "preserve-on-failure");

  entry.compatibleFirmware = nullptr;
  EXPECT_EQ(makePlan(entry, x4, plan), Result::INCOMPATIBLE_TARGET);
  EXPECT_STREQ(plan.id, "preserve-on-failure");
  entry.compatibleFirmware = firmware;
  entry.assetPath = "language/fr/1.0.0/../evil.yaml";
  EXPECT_EQ(makePlan(entry, x4, plan), Result::INVALID_PATH);
  entry.assetPath = "language/fr/1.0.0/fr.yaml";
  entry.category = "offline-bundle";
  EXPECT_EQ(makePlan(entry, x4, plan), Result::UNSUPPORTED_CATEGORY);
  entry.category = "language";
  entry.format = "yaml-v1";
  entry.bytes = MAX_LANGUAGE_BYTES + 1;
  EXPECT_EQ(makePlan(entry, x4, plan), Result::INVALID_SIZE);
  entry.bytes = 1024;
  entry.sha256 = "not-a-digest";
  EXPECT_EQ(makePlan(entry, x4, plan), Result::INVALID_HASH);
  entry.sha256 = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  entry.version = "1.0";
  EXPECT_EQ(makePlan(entry, x4, plan), Result::INVALID_METADATA);
}

TEST(AssetCatalog, NooirFinnishPackIsInMainRegistryAndLegacySupplementRemainsBounded) {
  EXPECT_TRUE(parse(catalog(entry("fi"))));
  EXPECT_FALSE(parse(catalog(entry("pt"))));  // No Portuguese CPHY v1 pack is generated for this firmware.

  Options options;
  options.finnishSupplement = true;
  char path[MAX_CATALOG_PATH];
  EXPECT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/stable/hyphenation/fi.json");
  EXPECT_TRUE(parse(catalog(entry("fi")), options));
  EXPECT_FALSE(parse(catalog(entry("fr")), options));
  EXPECT_FALSE(parse(catalog(entry("fi") + "," + entry("fi")), options));
  EXPECT_TRUE(parse(catalog(entry("fr"))));  // Main catalog remains available.
}

TEST(AssetCatalog, DiscoveryPathsKeepContractsAndChannelsSeparate) {
  char path[MAX_CATALOG_PATH];
  auto options = translationOptions();
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_EQ(std::string(path), "catalogs/stable/translation/" + hash + "/" + oldHash + ".json");
  const std::string original(path);
  options.expectedSource = oldHash.c_str();
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_NE(std::string(path), original);
  options.expectedSource = hash.c_str();
  options.expectedKeyset = hash.c_str();
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_NE(std::string(path), original);
  options = translationOptions();
  options.expectedChannel = Channel::Rc;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_EQ(std::string(path), "catalogs/rc/translation/" + hash + "/" + oldHash + ".json");
  options.expectedKind = Kind::Hyphenation;
  options.expectedSource = options.expectedKeyset = nullptr;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/rc/hyphenation.json");
  options.expectedChannel = Channel::Stable;
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  EXPECT_STREQ(path, "catalogs/stable/hyphenation.json");
}
TEST(AssetCatalog, DiscoveryPathsRejectInvalidContractsAndShortBuffers) {
  char path[MAX_CATALOG_PATH];
  auto options = translationOptions();
  ASSERT_TRUE(catalogPath(options, path, sizeof(path)));
  const size_t length = std::strlen(path);
  EXPECT_FALSE(catalogPath(options, path, length));
  EXPECT_STREQ(path, "");
  EXPECT_TRUE(catalogPath(options, path, length + 1));
  EXPECT_FALSE(catalogPath(options, nullptr, sizeof(path)));
  EXPECT_FALSE(catalogPath(options, path, 0));
  for (const char* bad : {static_cast<const char*>(nullptr), "", "../invalid", "abcd"}) {
    options = translationOptions();
    options.expectedSource = bad;
    EXPECT_FALSE(catalogPath(options, path, sizeof(path)));
    EXPECT_STREQ(path, "");
    options = translationOptions();
    options.expectedKeyset = bad;
    EXPECT_FALSE(catalogPath(options, path, sizeof(path)));
  }
  const std::string uppercase(64, 'A');
  options = translationOptions();
  options.expectedSource = uppercase.c_str();
  EXPECT_FALSE(catalogPath(options, path, sizeof(path)));
}

TEST(AssetCatalog, ValidBytewiseAndEveryChunkBoundary) {
  const auto input = catalog();
  for (size_t chunk = 1; chunk <= input.size(); ++chunk) EXPECT_TRUE(parse(input, {}, chunk)) << chunk;
  EXPECT_TRUE(parse(catalog("")));
  EXPECT_TRUE(parse(catalog(entry("FR", true), true), translationOptions()));
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  EXPECT_TRUE(parser.finish());
  EXPECT_EQ(output->count, 1u);
  EXPECT_STREQ(output->entries[0].code, "fr");
  EXPECT_EQ(output->entries[0].bytes, 1u);
  EXPECT_STREQ(output->revision, revision.c_str());
  EXPECT_EQ(parser.receivedBytes(), input.size());
  EXPECT_FALSE(parser.feed("", 0));
}
TEST(AssetCatalog, ProducerFixtures) {
  const auto hyphenation = fixture("hyphenation.json");
  ASSERT_FALSE(hyphenation.empty());
  EXPECT_TRUE(parse(hyphenation));
  const auto translation = fixture("translation.json");
  ASSERT_FALSE(translation.empty());
  auto options = translationOptions();
  const auto sourceAt = translation.find("\"source\":\"");
  const auto keysetAt = translation.find("\"keyset\":\"");
  ASSERT_NE(sourceAt, std::string::npos);
  ASSERT_NE(keysetAt, std::string::npos);
  const auto source = translation.substr(sourceAt + 10, 64);
  const auto keyset = translation.substr(keysetAt + 10, 64);
  options.expectedSource = source.c_str();
  options.expectedKeyset = keyset.c_str();
  EXPECT_TRUE(parse(translation, options));
}
TEST(AssetCatalog, FieldOrderIsIndependent) {
  auto input = catalog();
  const auto at = input.find(",\"entries\":");
  input = "{" + input.substr(at + 1, input.size() - at - 2) + "," + input.substr(1, at - 1) + "}";
  EXPECT_TRUE(parse(input));
  EXPECT_TRUE(parse(catalog("{\"sha256\":\"" + hash + "\",\"bytes\":262144,\"code\":\"fr\"}")));
}
TEST(AssetCatalog, TruncationAtEveryByteFailsAndErrorIsSticky) {
  const auto input = catalog();
  for (size_t i = 0; i < input.size(); ++i) EXPECT_FALSE(parse(input.substr(0, i))) << i;
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  EXPECT_FALSE(parser.feed("!", 1));
  const char* error = parser.error();
  EXPECT_FALSE(parser.feed(input.data(), input.size()));
  EXPECT_FALSE(parser.finish());
  EXPECT_EQ(error, parser.error());
}
TEST(AssetCatalog, MalformedJsonAndWrongTypesFail) {
  const auto input = catalog();
  for (const auto* value : {"null", "true", "false", "[]", "{}", "\"1\"", "-1", "1.0", "1e0", "01", "+1", "1 1"})
    EXPECT_FALSE(parse(replace(input, "\"schema\":1", std::string("\"schema\":") + value))) << value;
  for (const auto* value : {"null", "true", "0", "{}", "\"\""})
    EXPECT_FALSE(parse(replace(input, "[" + entry() + "]", value))) << value;
  EXPECT_FALSE(parse(input + "{}"));
  EXPECT_FALSE(parse(input + "x"));
  EXPECT_FALSE(parse(replace(input, "]}", ",]}")));
  EXPECT_FALSE(parse(replace(input, "]}", "],}")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1,", "\"bytes\":1,,")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1", "\"bytes\" 1")));
  EXPECT_FALSE(parse(replace(input, "\"bytes\":1", "\"bytes\":1e2")));
  EXPECT_FALSE(parse(replace(input, "\"fr\"", "[\"fr\"]")));
  EXPECT_FALSE(parse(replace(input, "\"fr\"", "{\"a\":{\"b\":{\"c\":1}}}")));
  EXPECT_FALSE(parse("\xef\xbb\xbf" + input));
  EXPECT_FALSE(parse(std::string(10000, '[')));
}
TEST(AssetCatalog, RequiredDuplicateUnknownAndForbiddenFields) {
  const auto input = catalog();
  for (const auto* key :
       {"schema", "kind", "channel", "revision", "format", "requires", "notices", "sources", "entries"}) {
    const auto start = input.find(std::string("\"") + key + "\":");
    const auto end = input.find(',', start);
    auto removed = input;
    if (std::string(key) == "entries")
      removed.erase(start - 1, input.size() - start);
    else
      removed.erase(start, end - start + 1);
    EXPECT_FALSE(parse(removed)) << key;
  }
  for (const auto* field : {"\"schema\":1", "\"sc\\u0068ema\":1", "\"extra\":1", "\"source\":\"x\"", "\"keyset\":\"x\"",
                            "\"01234567890123456789012345678901\":1"})
    EXPECT_FALSE(parse("{" + std::string(field) + "," + input.substr(1))) << field;
  for (const auto* field :
       {"\"code\":\"fr\"", "\"bytes\":1", "\"sha256\":\"x\"", "\"name\":\"French\"", "\"url\":\"x\""})
    EXPECT_FALSE(parse(catalog("{" + std::string(field) + "," + entry().substr(1)))) << field;
  EXPECT_FALSE(parse(catalog("{}")));
  EXPECT_FALSE(parse(catalog(entry("FR"), true), translationOptions()));
  EXPECT_FALSE(
      parse(replace(catalog(entry("FR", true), true), ",\"keyset\":\"" + oldHash + "\"", ""), translationOptions()));
}
TEST(AssetCatalog, CompatibilityAndRegistryFailClosed) {
  const auto input = catalog();
  for (const auto* field : {"schema", "format"})
    EXPECT_FALSE(parse(replace(input, std::string("\"") + field + "\":1", std::string("\"") + field + "\":2")));
  EXPECT_FALSE(parse(replace(input, "\"requires\":0", "\"requires\":1")));
  EXPECT_FALSE(parse(replace(input, "stable", "rc")));
  Options rc;
  rc.expectedChannel = Channel::Rc;
  EXPECT_TRUE(parse(replace(input, "stable", "rc"), rc));
  EXPECT_FALSE(parse(replace(input, "hyphenation", "translation")));
  auto options = translationOptions();
  const auto translation = catalog(entry("FR", true), true);
  EXPECT_FALSE(parse(replace(translation, "\"source\":\"" + hash, "\"source\":\"" + oldHash), options));
  options.supportedTranslation = [](const char*, void*) { return false; };
  EXPECT_TRUE(parse(translation, options));
  options.supportedTranslation = nullptr;
  EXPECT_FALSE(parse(translation, options));
  options = translationOptions();
  options.expectedSource = nullptr;
  EXPECT_FALSE(parse(translation, options));
  for (const auto* code :
       {"en", "EN", "Fr", "nl", "", "../fr", "a/b", "1fr", "fr.fr", "fr%2f", "é", "abcdefghijklmnopqrstuvwxyzabcdef"})
    EXPECT_FALSE(parse(catalog(entry(code)))) << code;
  EXPECT_FALSE(parse(catalog(entry("EN", true), true), translationOptions()));
}
TEST(AssetCatalog, FutureTranslationsAreValidatedBeforeFiltering) {
  auto options = translationOptions();
  options.supportedTranslation = [](const char* code, void*) { return std::strcmp(code, "FR") == 0; };
  const auto input = catalog(entry("NEW", true) + ',' + entry("FR", true) + ',' + entry("OTHER", true), true);
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, options);
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  ASSERT_EQ(output->count, 1u);
  EXPECT_STREQ(output->entries[0].code, "FR");
  EXPECT_STREQ(output->entries[0].sha256, hash.c_str());
  EXPECT_TRUE(parse(catalog(entry("NEW", true), true), options));
  EXPECT_FALSE(parse(catalog(entry("NEW", true) + ',' + entry("new", true), true), options));
  EXPECT_FALSE(parse(catalog(replace(entry("NEW", true), hash, "bad"), true), options));
  EXPECT_FALSE(parse(catalog(replace(entry("NEW", true), "French", ""), true), options));
  EXPECT_FALSE(parse(catalog(replace(entry("NEW", true), "\"bytes\":1", "\"bytes\":262145"), true), options));
  EXPECT_FALSE(parse(catalog(entry("NEW", true), true) + "{}", options));
  options.supportedTranslation = [](const char*, void*) { return false; };
  auto empty = std::make_unique<Catalog>();
  Parser emptyParser(*empty, options);
  ASSERT_TRUE(emptyParser.feed(input.data(), input.size()));
  ASSERT_TRUE(emptyParser.finish());
  EXPECT_EQ(empty->count, 0u);
  std::string entries;
  for (size_t i = 0; i <= MAX_ENTRIES; ++i) {
    if (!entries.empty()) entries += ',';
    entries += entry("NEW" + std::to_string(i), true);
  }
  EXPECT_FALSE(parse(catalog(entries, true), options));
}

TEST(AssetCatalog, SizeAndHashBounds) {
  for (const auto* number : {"0", "262145", "4294967295", "4294967296", "999999999999999999999"})
    EXPECT_FALSE(parse(replace(catalog(), "\"bytes\":1", std::string("\"bytes\":") + number))) << number;
  EXPECT_TRUE(parse(replace(catalog(), "\"bytes\":1", "\"bytes\":262144")));
  for (const auto& bad : {std::string(63, 'a'), std::string(65, 'a'), std::string(64, 'A'), std::string(64, 'g')})
    EXPECT_FALSE(parse(replace(catalog(), hash, bad)));
  EXPECT_FALSE(parse(replace(catalog(), revision, std::string(40, 'C'))));
  for (const auto* bad : {"../notices.json", "https://evil/notices.json", "NOTICES.json"})
    EXPECT_FALSE(parse(replace(catalog(), "notices.json", bad)));
}
TEST(AssetCatalog, EntryCountCollisionAndTotalBodyCaps) {
  std::string entries;
  for (const auto* code : {"de", "es", "fi", "fr", "it", "pl", "ru", "sv", "uk"}) {
    if (!entries.empty()) entries += ',';
    entries += entry(code);
  }
  EXPECT_TRUE(parse(catalog(entries)));
  EXPECT_FALSE(parse(catalog(entries + ',' + entry("fr"))));
  EXPECT_FALSE(parse(catalog(entry() + ',' + entry())));
  EXPECT_FALSE(parse(catalog(entry("FR", true) + ',' + entry("fr", true), true), translationOptions()));
  entries.clear();
  for (size_t i = 0; i < MAX_ENTRIES; ++i) {
    if (!entries.empty()) entries += ',';
    entries += entry("L" + std::to_string(i), true);
  }
  EXPECT_TRUE(parse(catalog(entries, true), translationOptions()));
  EXPECT_FALSE(parse(catalog(entries + ',' + entry("L48", true), true), translationOptions()));
  auto exact = catalog();
  exact.resize(MAX_CATALOG_BYTES, ' ');
  EXPECT_TRUE(parse(exact));
  EXPECT_FALSE(parse(exact + ' '));
  EXPECT_FALSE(parse(exact + ' ', {}, exact.size() + 1));
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  EXPECT_TRUE(parser.feed(nullptr, 0));
  EXPECT_FALSE(parser.feed(nullptr, 1));
  EXPECT_LT(sizeof(Catalog) + sizeof(Parser), 16384u);
}
TEST(AssetCatalog, UnicodeEscapesAndDecodedIdentity) {
  EXPECT_TRUE(parse(replace(catalog(), "\"fr\"", "\"\\u0066r\"")));
  auto input = catalog(entry("FR", true), true);
  const auto options = translationOptions();
  for (const auto* name : {"Español", "\\u010c\\u0065ština", "\\ud83d\\ude00", "quote\\\"slash\\/back\\\\", "العربية"})
    EXPECT_TRUE(parse(replace(input, "French", name), options)) << name;
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, options);
  input = replace(input, "French", "\\u00e9\\ud83d\\ude00");
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  EXPECT_STREQ(output->entries[0].name, "é😀");
  EXPECT_FALSE(parse(catalog(entry("FR", true) + ',' + entry("\\u0046R", true), true), options));
}
TEST(AssetCatalog, InvalidUnicodeControlsAndDecodedByteLimits) {
  const auto input = catalog(entry("FR", true), true);
  const auto options = translationOptions();
  for (const auto& name : {std::string("\\ud800"),
                           std::string("\\udc00"),
                           std::string("\\ud800\\u0041"),
                           std::string("\\ud800x"),
                           std::string("\\ud800\\x0000"),
                           std::string("\\uZZZZ"),
                           std::string("\\x20"),
                           std::string("\\u0000"),
                           std::string("\\u007f"),
                           std::string("\\u0080"),
                           std::string("\\b"),
                           std::string("\\n"),
                           std::string("\xc0\x80"),
                           std::string("\xe0\x80\x80"),
                           std::string("\xed\xa0\x80"),
                           std::string("\xf4\x90\x80\x80"),
                           std::string("\x80"),
                           std::string("\xf5\x80\x80\x80"),
                           std::string("\xc2"),
                           std::string("\xc2\\u00a0"),
                           std::string("\xe2"),
                           std::string("\xc2\x9f"),
                           std::string("\n"),
                           std::string(""),
                           std::string(96, 'a')})
    EXPECT_FALSE(parse(replace(input, "French", name), options)) << name;
  EXPECT_TRUE(parse(replace(input, "French", std::string(95, 'a')), options));
  std::string unicode;
  for (size_t i = 0; i < 47; ++i) unicode += "\\u00e9";
  EXPECT_TRUE(parse(replace(input, "French", unicode + "a"), options));
  EXPECT_FALSE(parse(replace(input, "French", unicode + "\\u00e9"), options));
  EXPECT_TRUE(parse(catalog(entry("A" + std::string(30, 'b'), true), true), options));
  EXPECT_FALSE(parse(catalog(entry("A" + std::string(31, 'b'), true), true), options));
}
TEST(AssetCatalog, PreviousHashClassificationAndImmutablePath) {
  const auto withPrevious = replace(entry(), "}", ",\"previous\":\"" + oldHash + "\"}");
  auto output = std::make_unique<Catalog>();
  Parser parser(*output, {});
  const auto input = catalog(withPrevious);
  ASSERT_TRUE(parser.feed(input.data(), input.size()));
  ASSERT_TRUE(parser.finish());
  EXPECT_EQ(classifySource(output->entries[0], hash.c_str()), SourceStatus::Current);
  EXPECT_EQ(classifySource(output->entries[0], oldHash.c_str()), SourceStatus::Previous);
  EXPECT_EQ(classifySource(output->entries[0], std::string(64, 'c').c_str()), SourceStatus::Different);
  EXPECT_EQ(classifySource(output->entries[0], nullptr), SourceStatus::Different);
  EXPECT_EQ(classifySource(output->entries[0], ""), SourceStatus::Different);
  char path[160];
  ASSERT_TRUE(immutableAssetPath(*output, output->entries[0], path, sizeof(path)));
  EXPECT_EQ(std::string(path), "snapshots/" + revision + "/hyphenation/" + hash + ".cphyph");
  const size_t length = std::strlen(path);
  EXPECT_FALSE(immutableAssetPath(*output, output->entries[0], path, length));
  EXPECT_STREQ(path, "");
  EXPECT_TRUE(immutableAssetPath(*output, output->entries[0], path, length + 1));
  EXPECT_FALSE(parse(catalog(replace(withPrevious, oldHash, hash))));
  EXPECT_FALSE(
      parse(catalog(replace(withPrevious, "\"previous\":\"" + oldHash + "\"", "\"previous\":[\"" + oldHash + "\"]"))));
  output->kind = Kind::Translation;
  ASSERT_TRUE(immutableAssetPath(*output, output->entries[0], path, sizeof(path)));
  EXPECT_EQ(std::string(path), "snapshots/" + revision + "/translation/" + hash + ".yaml");
}
}  // namespace
