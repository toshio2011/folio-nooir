"""Add the small redirect/header API gap to the downloaded native HTTP shim."""

from pathlib import Path

Import("env")  # noqa: F821 -- provided by PlatformIO


if str(env.get("PIOENV") or "") in ("simulator_x4", "simulator_x3"):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    header_path = (
        project_dir
        / ".pio"
        / "libdeps"
        / str(env.get("PIOENV"))
        / "simulator"
        / "src"
        / "esp_http_client.h"
    )

    if not header_path.is_file():
        print("Simulator HTTP compatibility: simulator dependency not installed yet")
    else:
        header = header_path.read_text(encoding="utf-8")
        if "esp_http_client_get_url(" not in header:
            anchor = "inline esp_err_t\nesp_http_client_set_redirection("
            if anchor not in header:
                raise RuntimeError("Simulator esp_http_client.h redirect anchor missing")
            helpers = r'''inline esp_err_t esp_http_client_get_url(esp_http_client_handle_t handle,
                                                char *buffer, int bufferSize) {
  if (!handle || !handle->config.url || !buffer || bufferSize <= 0)
    return ESP_FAIL;
  const size_t length = std::strlen(handle->config.url);
  if (length >= static_cast<size_t>(bufferSize))
    return ESP_FAIL;
  std::memcpy(buffer, handle->config.url, length + 1);
  return ESP_OK;
}

inline esp_err_t esp_http_client_delete_header(esp_http_client_handle_t handle,
                                                const char *name) {
  if (!handle || !name)
    return ESP_FAIL;
  handle->headers.erase(name);
  return ESP_OK;
}

'''
            header = header.replace(anchor, helpers + anchor, 1)

        header_path.write_text(header, encoding="utf-8", newline="")
        print("Patched simulator HTTP shim with bounded URL and header helpers")
