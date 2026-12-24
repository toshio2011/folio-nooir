"""Embed the licensed Lexend Deca regular face as the bounded Reader fallback."""

from pathlib import Path
import hashlib

Import("env")

defines = env.get("CPPDEFINES", [])


def is_native_font_define(entry):
    if isinstance(entry, tuple):
        return entry[0] == "FREEINK_CAP_NATIVE_FONTS" and (len(entry) == 1 or str(entry[1]) != "0")
    name, _, value = str(entry).partition("=")
    return name == "FREEINK_CAP_NATIVE_FONTS" and (not value or value != "0")


native_enabled = any(is_native_font_define(entry) for entry in defines)
if native_enabled:
    project = Path(env.subst("$PROJECT_DIR"))
    build = Path(env.subst("$BUILD_DIR")) / "generated-font-fallback"
    build.mkdir(parents=True, exist_ok=True)
    source = project / "resources/fonts/native/LexendDeca/lexenddeca_regular.ttf"
    data = source.read_bytes()
    sha256 = hashlib.sha256(data).hexdigest()
    if sha256 != "e826505117fd4f764406df276b43456afaa4772b757a96cb7c8a7825df8f40f4":
        raise RuntimeError(f"Embedded fallback font provenance mismatch: {sha256}")
    identity = 2166136261
    for value in data:
        identity = ((identity ^ value) * 16777619) & 0xFFFFFFFF
    output = build / "NooirLexendFallback.generated.h"
    with output.open("w", encoding="ascii") as header:
        header.write("#pragma once\n#include <cstddef>\n#include <cstdint>\n")
        header.write("static const uint8_t nooirLexendFallbackBytes[] = {\n")
        for offset in range(0, len(data), 16):
            header.write("  " + ", ".join(f"0x{value:02x}" for value in data[offset:offset + 16]) + ",\n")
        header.write("};\n")
        header.write(f"static constexpr size_t nooirLexendFallbackSize = {len(data)}u;\n")
        header.write(f"static constexpr uint32_t nooirLexendFallbackIdentity = 0x{identity:08x}u;\n")
    env.Append(CPPPATH=[str(build)])
