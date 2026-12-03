"""Resolve PlatformIO firmware artifact destinations."""

from pathlib import Path


def firmware_destination(
    project_dir: Path,
    profile: str,
    exact_output: str | None = None,
    output_dir: str | None = None,
) -> Path:
    """Resolve exact-file, per-profile, or legacy artifact destination.

    ``NOOIR_FIRMWARE_OUTPUT`` remains the highest-priority exact-file override.
    ``NOOIR_FIRMWARE_OUTPUT_DIR`` places each PlatformIO environment under its
    own directory. With neither override, preserve the existing project path.
    """
    if exact_output:
        return Path(exact_output).expanduser()
    if output_dir:
        if not profile or Path(profile).name != profile or profile in {".", ".."}:
            raise ValueError(f"Unsafe PlatformIO environment name: {profile!r}")
        return Path(output_dir).expanduser() / profile / "firmware.bin"
    return Path(project_dir) / "artifacts" / "firmware.bin"
