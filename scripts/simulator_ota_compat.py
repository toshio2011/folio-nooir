"""Adapt the pinned host-only OTA stub to the shared updater interface."""

from pathlib import Path

Import("env")  # noqa: F821 -- provided by PlatformIO


simulator_env = str(env.get("PIOENV") or "")
if simulator_env in (
    "simulator_x4",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
    simulator_model = {
        "simulator_x4": "Original X4",
        "simulator_x3": "X3",
        "simulator_x4pro_touch": "X4 Pro",
        "simulator_picco_touch": "BOOX Picco",
    }[simulator_env]
    project_dir = Path(env.subst("$PROJECT_DIR"))
    ota_path = (
        project_dir
        / ".pio"
        / "libdeps"
        / simulator_env
        / "simulator"
        / "src"
        / "simulator_ota.cpp"
    )

    if not ota_path.is_file():
        print("Simulator OTA compatibility: simulator dependency not installed yet")
    else:
        source = ota_path.read_text(encoding="utf-8")
        old = '''#else
OtaUpdater::OtaUpdaterError
OtaUpdater::installUpdate(ProgressCallback onProgress, void *ctx) {
  LOG_DBG("OTA", "[SIM] OTA install is not supported in the native simulator");
  processedSize = 1;
  totalSize = 1;
  if (onProgress)
    onProgress(ctx);
  return INTERNAL_UPDATE_ERROR;
}
#endif'''
        phase_only = '''#else
OtaUpdater::OtaUpdaterError
OtaUpdater::installUpdate(ProgressCallback onProgress, void *ctx,
                          PhaseCallback onPhase) {
  LOG_DBG("OTA", "[SIM] OTA install is not supported in the native simulator");
  if (onPhase)
    onPhase(ctx, InstallPhase::DOWNLOADING);
  processedSize = 1;
  totalSize = 1;
  if (onProgress)
    onProgress(ctx);
  if (onPhase)
    onPhase(ctx, InstallPhase::VERIFYING);
  if (onPhase)
    onPhase(ctx, InstallPhase::INSTALLING);
  return INTERNAL_UPDATE_ERROR;
}
#endif'''
        adapted = f'''#else
const char* OtaUpdater::getDeviceModelName() const {{
  return "{simulator_model}";
}}

OtaUpdater::OtaUpdaterError
OtaUpdater::installUpdate(ProgressCallback onProgress, void *ctx,
                          PhaseCallback onPhase) {{
  LOG_DBG("OTA", "[SIM] OTA install is not supported in the native simulator");
  if (onPhase)
    onPhase(ctx, InstallPhase::DOWNLOADING);
  processedSize = 1;
  totalSize = 1;
  if (onProgress)
    onProgress(ctx);
  if (onPhase)
    onPhase(ctx, InstallPhase::VERIFYING);
  if (onPhase)
    onPhase(ctx, InstallPhase::INSTALLING);
  return INTERNAL_UPDATE_ERROR;
}}
#endif'''

        if adapted not in source:
            if old in source:
                source = source.replace(old, adapted, 1)
            elif phase_only in source:
                source = source.replace(phase_only, adapted, 1)
            else:
                raise RuntimeError("Pinned simulator OTA stub changed; review its update signature")
            ota_path.write_text(source, encoding="utf-8", newline="")
            print("Patched simulator OTA stub with shared model and update phase support")
        else:
            print("Simulator OTA stub already supports update phase callbacks")
