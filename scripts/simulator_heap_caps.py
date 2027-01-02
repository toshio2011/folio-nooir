"""Add the simulator-only DMA capability flag consumed by heap diagnostics."""

import re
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
    header_path = (
        project_dir / ".pio" / "libdeps" / simulator_profile / "simulator" / "src" / "esp_heap_caps.h"
    )
    if not header_path.is_file():
        print("Simulator heap-capability compatibility: simulator dependency not installed yet")
    else:
        header = header_path.read_text(encoding="utf-8")
        if not re.search(r"\bMALLOC_CAP_DMA\b", header):
            anchor = "constexpr unsigned MALLOC_CAP_8BIT = 1U << 3;\n"
            if anchor not in header:
                raise RuntimeError("Simulator heap-capability header shape changed; DMA flag not added")
            header = header.replace(anchor, anchor + "constexpr unsigned MALLOC_CAP_DMA = 1U << 4;\n", 1)
            header_path.write_text(header, encoding="utf-8", newline="")
            print("Added host-only MALLOC_CAP_DMA capability flag")
