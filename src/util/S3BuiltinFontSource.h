#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <cstdint>
#include <memory>

#include "S3NativeFontFamily.h"

// S3 renderer adapter keys only. Shared FamilyIds and persisted font settings
// remain owned by the C3 application contract.
enum class S3BuiltinTypeface : uint8_t { LexendDeca, Bitter };

// Stable built-in IDs owned by the shared Reader font preference contract.
// This S3 parser only maps the contract identifier to a hardware font source;
// it does not read or persist settings.
bool s3BuiltinTypefaceFromStableId(const char* stableFamilyId, S3BuiltinTypeface& typeface);
std::unique_ptr<S3NativeFontSource> openS3BuiltinTypeface(S3BuiltinTypeface typeface);

#endif  // FREEINK_CAP_NATIVE_FONTS
