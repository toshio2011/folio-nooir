#include <AssetCacheStorage.h>
#include <HalStorage.h>
#include <HyphenationPack.h>
#include <HyphenationPackStore.h>
#include <LanguageCache.h>
#include <LanguageRegistry.h>
#include <unistd.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {
const LanguageEntry czech{"czech", "cs", nullptr};
struct MockMscOwner {
  bool mounted = false;
  void acquire() {
    assert(!mounted && HalFile::liveFiles == 0);
    mounted = true;
  }
  void returnCard() {
    assert(mounted && HalFile::liveFiles == 0);
    mounted = false;
  }
};
void put32(uint8_t* p, uint32_t value) {
  for (unsigned i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(value >> (8 * i));
}
std::vector<uint8_t> czechPack(uint8_t edge = 'a') {
  using namespace hyphenation_pack;
  std::vector<uint8_t> bytes(PACK_HEADER_SIZE + 4, 0x42);
  std::fill_n(bytes.begin(), PACK_HEADER_SIZE, 0);
  std::memcpy(bytes.data(), "CPHY\1cs", 7);
  bytes[7] = bytes[8] = 2;
  bytes[24] = 0;
  bytes[25] = 1;
  bytes[26] = edge;
  bytes[27] = 255;
  put32(bytes.data() + 12, 1);
  put32(bytes.data() + 16, 4);
  put32(bytes.data() + 20, crc32(bytes.data() + PACK_HEADER_SIZE, 4));
  return bytes;
}
}  // namespace

const LanguageEntry* findLanguageEntry(const char* code) { return code && !std::strcmp(code, "cs") ? &czech : nullptr; }
void setExternalHyphenationLookup(ExternalHyphenationLookup) {}
namespace language_cache {
size_t slotOffset(size_t size, int slot) { return size - 2 * SLOT_SIZE + static_cast<size_t>(slot) * SLOT_SIZE; }
}  // namespace language_cache

int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string mode(argv[1]);
  const char* root = std::getenv("CROSSINK_TEST_SD");
  assert(root);
  if (mode == "validate-corrupt") {
    const std::string dir = std::string(root) + HyphenationPackStore::DIRECTORY;
    std::filesystem::create_directories(dir);
    auto bytes = czechPack();
    bytes.back() ^= 1;  // break the source CRC without changing its shape
    std::ofstream(std::string(root) + HyphenationPackStore::DIRECTORY + "/hyph-cs.cphyph", std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    assert(HyphenationPackStore::validateSource("/.crossink/hyphenation/hyph-cs.cphyph", "cs") ==
           hyphenation_pack::Result::Invalid);
    assert(HalFile::liveFiles == 0);
    assert(!std::filesystem::exists(std::string(root) + "/.crosspoint/asset-cache.bin"));
  } else if (mode == "install" || mode == "update-fail") {
    const std::string dir = std::string(root) + HyphenationPackStore::DIRECTORY;
    std::filesystem::create_directories(dir);
    const auto bytes = czechPack(mode == "install" ? 'a' : 'b');
    std::ofstream(std::string(root) + HyphenationPackStore::DIRECTORY + "/hyph-cs.cphyph", std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    if (mode == "install")
      assert(HyphenationPackStore::validateSource("/.crossink/hyphenation/hyph-cs.cphyph", "cs") ==
             hyphenation_pack::Result::Ok);
    assert(HalFile::liveFiles == 0);
    const auto result = HyphenationPackStore::install("cs");
    if (mode == "install")
      assert(result == hyphenation_pack::Result::Ok);
    else
      assert(result != hyphenation_pack::Result::Ok);
    assert(HalFile::liveFiles == 0);
    assert(std::filesystem::exists(std::string(root) + "/.crosspoint/asset-cache.bin"));
    if (mode == "install") {
      HyphenationPackStore::LocalPack packs[4]{};
      assert(HyphenationPackStore::listLocalPacks(packs, 4) == 1);
      assert(!packs[0].installed && packs[0].hasSource && !std::strcmp(packs[0].code, "cs"));
      assert(HalFile::liveFiles == 0);
    }
  } else if (mode == "boot") {
    assert(HyphenationPackStore::begin());
    assert(HyphenationPackStore::isInstalled("cs"));
    ExternalHyphenationPatterns patterns{};
    assert(HyphenationPackStore::lookup("cs", patterns));
    assert(patterns.patterns.data && patterns.patterns.size == 4 && patterns.patterns.rootOffset == 1);
    assert(patterns.patterns.data[2] == 'a');  // failed update did not replace the committed generation
    assert(HalFile::liveFiles == 0);
    MockMscOwner msc;
    msc.acquire();  // model USB MSC taking exclusive access to the SD card
    msc.returnCard();
    assert(!msc.mounted && HalFile::liveFiles == 0);
    assert(HyphenationPackStore::isInstalled("cs"));  // mapped resource remains valid after handoff
  } else {
    assert(false);
  }
}
