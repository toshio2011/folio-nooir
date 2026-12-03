"""Copy the finished PlatformIO firmware to the project's artifacts folder."""

from pathlib import Path
import importlib.util
import os
import shutil


Import("env")  # noqa: F821  -- provided by PlatformIO at script load
helper_path = Path(env.subst("$PROJECT_DIR")) / "scripts" / "firmware_output.py"  # noqa: F821
helper_spec = importlib.util.spec_from_file_location("nooir_firmware_output", helper_path)
if helper_spec is None or helper_spec.loader is None:
    raise ImportError(f"Could not load firmware output helper: {helper_path}")
helper_module = importlib.util.module_from_spec(helper_spec)
helper_spec.loader.exec_module(helper_module)
firmware_destination = helper_module.firmware_destination


def copy_firmware(source, target, env):  # noqa: F811, ARG001
    """Keep a convenient, stable copy of the successful build output."""
    # SCons passes ``source`` as a node list.  Use PlatformIO's resolved build
    # path directly so this also works when the callback receives a single node.
    source_path = Path(env.subst("$BUILD_DIR/firmware.bin"))
    if not source_path.exists() and source:
        candidate = source[0] if isinstance(source, (list, tuple)) else source
        source_path = Path(str(candidate))
    destination = firmware_destination(
        project_dir=Path(env.subst("$PROJECT_DIR")),
        profile=env.subst("$PIOENV"),
        exact_output=os.environ.get("NOOIR_FIRMWARE_OUTPUT"),
        output_dir=os.environ.get("NOOIR_FIRMWARE_OUTPUT_DIR"),
    )
    if destination.exists():
        raise RuntimeError(f"Refusing to overwrite existing firmware artifact: {destination}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source_path, destination)
    print(f"Firmware copied to: {destination}")


env.AddPostAction("$BUILD_DIR/firmware.bin", copy_firmware)  # noqa: F821
