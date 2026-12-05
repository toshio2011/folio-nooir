#pragma once

#include <array>
#include <cstdint>

// Shared application identity for the five supported hardware models. This
// table intentionally describes only MCU and memory/rendering boundaries that
// are stable across the audited source trees. Pin, input, power, and display
// policy remain owned by the corresponding hardware adapter.
namespace NooirDeviceProfile {

enum class Model : uint8_t { X3, OriginalX4, X4Pro, X4Classic, BooxPicco };
enum class Mcu : uint8_t { Esp32C3, Esp32S3 };

struct Profile {
  Model model;
  Mcu mcu;
  bool runtimeSelectable;
  bool hasPsram;
  bool nativeFonts;
};

inline constexpr std::array<Profile, 5> kProfiles{{
    {Model::X3, Mcu::Esp32C3, true, false, false},
    {Model::OriginalX4, Mcu::Esp32C3, true, false, false},
    {Model::X4Pro, Mcu::Esp32S3, false, true, true},
    {Model::X4Classic, Mcu::Esp32S3, false, true, true},
    {Model::BooxPicco, Mcu::Esp32S3, false, true, true},
}};

constexpr const Profile& forModel(const Model model) {
  for (const auto& profile : kProfiles) {
    if (profile.model == model) return profile;
  }
  // The closed Model enum and table are kept in the same header. Return X3 as
  // a deterministic fallback for defensive use by non-validated enum values.
  return kProfiles[0];
}

constexpr bool isC3(const Model model) { return forModel(model).mcu == Mcu::Esp32C3; }

static_assert(!forModel(Model::X3).hasPsram && !forModel(Model::OriginalX4).hasPsram);
static_assert(!forModel(Model::X3).nativeFonts && !forModel(Model::OriginalX4).nativeFonts);
static_assert(forModel(Model::X4Pro).hasPsram && forModel(Model::X4Classic).hasPsram &&
              forModel(Model::BooxPicco).hasPsram);

}  // namespace NooirDeviceProfile
