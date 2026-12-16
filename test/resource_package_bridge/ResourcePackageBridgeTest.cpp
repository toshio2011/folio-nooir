#include <ResourcePackageBridge.h>
#include <cstdio>

#include <cassert>
#include <cstdint>
#include <cstring>

using namespace ResourcePackageBridge;

namespace {
struct Case {
  const char* category;
  Kind kind;
  uint32_t maximum;
};

bool acceptsAllFiveKindsAndExistingLimits() {
  static constexpr const char* devices[] = {"x4"};
  static constexpr const char* firmwares[] = {"1.6.8"};
  static constexpr char digest[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  static constexpr Case cases[] = {
      {"language", Kind::Language, MAX_LANGUAGE_BYTES},
      {"hyphenation", Kind::Hyphenation, MAX_HYPHENATION_BYTES},
      {"bitmap-font", Kind::BitmapFont, MAX_BITMAP_FONT_BYTES},
      {"native-font", Kind::NativeFont, MAX_NATIVE_FONT_BYTES},
      {"dictionary", Kind::Dictionary, MAX_DICTIONARY_BYTES},
  };
  assert(static_cast<uint8_t>(Kind::Language) == 0);
  assert(static_cast<uint8_t>(Kind::Hyphenation) == 1);
  for (const auto& item : cases) {
    char path[128];
    const int length = std::snprintf(path, sizeof(path), "%s/demo/1.0.0/package.zip", item.category);
    assert(length > 0 && static_cast<size_t>(length) < sizeof(path));
    WebsiteEntryView entry{item.category, "demo", "1.0.0", path, digest, 1, devices, 1, firmwares, 1};
    Plan plan{};
    assert(makePlan(entry, Target{"x4", "1.6.8"}, plan) == Result::OK);
    assert(plan.kind == item.kind && plan.bytes == 1);
    assert(std::strcmp(plan.assetPath, path) == 0);
    assert(std::strcmp(plan.sha256, digest) == 0);

    entry.bytes = static_cast<uint64_t>(item.maximum) + 1;
    assert(makePlan(entry, Target{"x4", "1.6.8"}, plan) == Result::INVALID_SIZE);
  }
  return true;
}
}  // namespace

int main() {
  assert(acceptsAllFiveKindsAndExistingLimits());
  return 0;
}
