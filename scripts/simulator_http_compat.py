"""Add the small redirect/header API gap to the downloaded native HTTP shim."""

from pathlib import Path
import re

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
        project_dir
        / ".pio"
        / "libdeps"
        / simulator_profile
        / "simulator"
        / "src"
        / "esp_http_client.h"
    )
    secure_header_path = (
        project_dir
        / ".pio"
        / "libdeps"
        / simulator_profile
        / "simulator"
        / "src"
        / "SecureHttpClient.h"
    )

    if not header_path.is_file() or not secure_header_path.is_file():
        print("Simulator HTTP compatibility: simulator dependency not installed yet")
    else:
        header = header_path.read_text(encoding="utf-8")
        secure_header = secure_header_path.read_text(encoding="utf-8")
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

        if "#include <functional>" not in secure_header:
            anchor = "#include <string>\n"
            if anchor not in secure_header:
                raise RuntimeError("Simulator SecureHttpClient.h string include missing")
            secure_header = secure_header.replace(
                anchor,
                "#include <cstddef>\n#include <cstdint>\n#include <functional>\n" + anchor,
                1,
            )

        if "using DataCallback = std::function<bool(const uint8_t* data, size_t len)>;" not in secure_header:
            class_match = re.search(r"class SecureHttpClient\s*\{\s*public:\s*", secure_header)
            if not class_match:
                raise RuntimeError("Simulator SecureHttpClient class anchor missing")
            if "using DataCallback =" not in secure_header:
                insertion = (
                    "  using DataCallback = std::function<bool(const uint8_t* data, size_t len)>;\n"
                    "  using AbortCallback = std::function<bool()>;\n"
                )
                secure_header = secure_header[: class_match.end()] + insertion + secure_header[class_match.end() :]

        if "int GET(const DataCallback& onData" not in secure_header:
            anchor = "  int GET() { return http_.GET(); }\n"
            if anchor not in secure_header:
                raise RuntimeError("Simulator SecureHttpClient GET anchor missing")
            callback_get = """  int GET(const DataCallback& onData, const AbortCallback& shouldAbort = nullptr) {
    callbackAborted_ = false;
    responseComplete_ = false;
    hasContentLength_ = false;
    contentLength_ = 0;
    const int status = http_.GET();
    if (status <= 0)
      return status;
    const String body = http_.getString();
    contentLength_ = body.length();
    hasContentLength_ = true;
    if (shouldAbort && shouldAbort()) {
      callbackAborted_ = true;
      return status;
    }
    if (onData && contentLength_ > 0 &&
        !onData(reinterpret_cast<const uint8_t*>(body.c_str()), contentLength_)) {
      callbackAborted_ = true;
      return status;
    }
    responseComplete_ = true;
    return status;
  }
"""
            secure_header = secure_header.replace(anchor, anchor + callback_get, 1)

        if "bool responseComplete() const" not in secure_header:
            anchor = "  int getSize() { return http_.getSize(); }\n"
            if anchor not in secure_header:
                raise RuntimeError("Simulator SecureHttpClient getSize anchor missing")
            getters = """  bool responseComplete() const { return responseComplete_; }
  bool callbackAborted() const { return callbackAborted_; }
  bool hasContentLength() const { return hasContentLength_; }
  size_t getContentLength() const { return contentLength_; }
"""
            secure_header = secure_header.replace(anchor, anchor + getters, 1)

        if "bool callbackAborted() const" not in secure_header:
            if "bool aborted() const { return aborted_; }" in secure_header and "callbackStopped_" in secure_header:
                anchor = "  bool aborted() const { return aborted_; }\n"
                secure_header = secure_header.replace(
                    anchor, anchor + "  bool callbackAborted() const { return callbackStopped_; }\n", 1
                )
            elif "bool callbackAborted_ = false;" not in secure_header:
                raise RuntimeError("Simulator SecureHttpClient callback-abort API missing")
            elif "bool responseComplete() const" in secure_header:
                anchor = "  bool responseComplete() const"
                getter_start = secure_header.find(anchor)
                getter_end = secure_header.find("\n", getter_start) + 1
                secure_header = (
                    secure_header[:getter_end]
                    + "  bool callbackAborted() const { return callbackAborted_; }\n"
                    + secure_header[getter_end:]
                )

        if "bool responseComplete_ = false;" not in secure_header:
            anchor = "private:\n  NetworkClientSecure client_;\n"
            if anchor not in secure_header:
                raise RuntimeError("Simulator SecureHttpClient member anchor missing")
            members = """private:
  bool responseComplete_ = false;
  bool callbackAborted_ = false;
  bool hasContentLength_ = false;
  size_t contentLength_ = 0;
  NetworkClientSecure client_;
"""
            secure_header = secure_header.replace(anchor, members, 1)

        header_path.write_text(header, encoding="utf-8", newline="")
        secure_header_path.write_text(secure_header, encoding="utf-8", newline="")
        print("Patched simulator HTTP shim with bounded URL, headers, and callback helpers")
