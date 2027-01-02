#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include <memory>

class S3NativeFontSource;

// Opens the small, licensed Lexend Deca fallback compiled into native-font
// profiles. The source streams directly from mapped flash and allocates no
// full-font RAM copy.
std::unique_ptr<S3NativeFontSource> makeEmbeddedReaderFallbackFont();
#endif
