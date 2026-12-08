#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "S3NativeFontFamily.h"

#include <cstdint>
#include <memory>

// S3 renderer adapter keys only. Shared FamilyIds and persisted font settings
// remain owned by the C3 application contract.
enum class S3BuiltinTypeface : uint8_t { LexendDeca, Bitter };

std::unique_ptr<S3NativeFontSource> openS3BuiltinTypeface(S3BuiltinTypeface typeface);

#endif  // FREEINK_CAP_NATIVE_FONTS
