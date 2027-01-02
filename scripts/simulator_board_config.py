"""Provide the tiny BoardConfig surface used by the host simulator build.

The physical BoardConfig library is intentionally excluded from native builds.
Current shared settings/startup code still needs its touch capability query and
power-rail hook, so create a host-only header inside the downloaded simulator
dependency when that dependency does not provide one.
"""

from pathlib import Path


Import("env")  # noqa: F821 -- provided by PlatformIO


simulator_profile = str(env.get("PIOENV") or "")
if simulator_profile in (
    "simulator_x4",
    "simulator_x4classic",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    simulator_dir = project_dir / ".pio" / "libdeps" / simulator_profile / "simulator"
    header_path = simulator_dir / "src" / "BoardConfig.h"

    if not header_path.is_file():
        header_path.write_text(
            """#pragma once

// Host-only compatibility for current Nooir shared startup/settings code.
// Physical BoardConfig remains excluded from native simulator builds.
namespace BoardConfig {
inline bool hasTouch() {
#if defined(SIMULATOR_DEVICE_X4_PRO) || defined(SIMULATOR_DEVICE_PICCO)
  return true;
#else
  return false;
#endif
}
inline void holdPowerRails() {}
}  // namespace BoardConfig
""",
            encoding="utf-8",
            newline="",
        )
        print("Created simulator BoardConfig compatibility header")
    else:
        header = header_path.read_text(encoding="utf-8")
        legacy_touch = "inline bool hasTouch() { return false; }"
        if legacy_touch in header:
            header = header.replace(
                legacy_touch,
                """inline bool hasTouch() {
#if defined(SIMULATOR_DEVICE_X4_PRO) || defined(SIMULATOR_DEVICE_PICCO)
  return true;
#else
  return false;
#endif
}""",
                1,
            )
            header_path.write_text(header, encoding="utf-8", newline="")
