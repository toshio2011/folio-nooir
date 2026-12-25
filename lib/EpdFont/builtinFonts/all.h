#pragma once

// S3's native-font path keeps only Noto Serif 18 for sleep/recovery UI. C3
// links its compact Lexend bitmap fallback instead of the full Reader family.
#include <builtinFonts/notoserif_18_bold.h>
#include <builtinFonts/notoserif_18_regular.h>
#if !defined(FREEINK_CAP_NATIVE_FONTS) || !FREEINK_CAP_NATIVE_FONTS
#include <builtinFonts/lexenddeca_12_bold.h>
#include <builtinFonts/lexenddeca_12_regular.h>
#include <builtinFonts/lexenddeca_14_bold.h>
#include <builtinFonts/lexenddeca_14_regular.h>
#include <builtinFonts/lexenddeca_16_bold.h>
#include <builtinFonts/lexenddeca_16_regular.h>
#include <builtinFonts/lexenddeca_18_bold.h>
#include <builtinFonts/lexenddeca_18_regular.h>
#endif
#include <builtinFonts/notosans_8_regular.h>
#include <builtinFonts/arabic_12_bold.h>
#include <builtinFonts/arabic_12_regular.h>
#include <builtinFonts/arabic_14_bold.h>
#include <builtinFonts/arabic_14_regular.h>
#include <builtinFonts/arabic_16_bold.h>
#include <builtinFonts/arabic_16_regular.h>
#include <builtinFonts/arabic_18_bold.h>
#include <builtinFonts/arabic_18_regular.h>
#include <builtinFonts/ubuntu_10_bold.h>
#include <builtinFonts/ubuntu_10_regular.h>
#include <builtinFonts/ubuntu_12_bold.h>
#include <builtinFonts/ubuntu_12_regular.h>
