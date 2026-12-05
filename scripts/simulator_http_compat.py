"""Add the small redirect/header API gap to the downloaded native HTTP shim."""

from pathlib import Path
import re

Import("env")  # noqa: F821 -- provided by PlatformIO


if str(env.get("PIOENV") or "") in (
    "simulator_x4",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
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
    secure_header_path = (
        project_dir
        / ".pio"
        / "libdeps"
        / str(env.get("PIOENV"))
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

        if "using DataCallback =" not in secure_header or "using AbortCallback =" not in secure_header:
            class_public = re.search(r"class SecureHttpClient\s*\{\s*\n\s*public:\s*\n", secure_header)
            if not class_public:
                raise RuntimeError("Simulator SecureHttpClient class anchor missing")
            aliases = ""
            if "using DataCallback =" not in secure_header:
                aliases += "  using DataCallback = std::function<bool(const uint8_t*, size_t)>;\n"
            if "using AbortCallback =" not in secure_header:
                aliases += "  using AbortCallback = std::function<bool()>;\n"
            secure_header = secure_header[:class_public.end()] + aliases + secure_header[class_public.end():]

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

        if "bool callbackStopped_ = false;" not in secure_header and "bool callbackAborted_ = false;" not in secure_header:
            private_section = re.search(r"(?m)^[ \t]*private:\s*\n", secure_header)
            if not private_section:
                raise RuntimeError("Simulator SecureHttpClient member anchor missing")
            members = """private:
  bool responseComplete_ = false;
  bool callbackAborted_ = false;
  bool hasContentLength_ = false;
  size_t contentLength_ = 0;
  NetworkClientSecure client_;
"""
            secure_header = secure_header[:private_section.start()] + members + secure_header[private_section.end():]

        if "bool callbackAborted() const" not in secure_header:
            if "bool callbackStopped_ = false;" in secure_header:
                getter = "  bool callbackAborted() const { return callbackStopped_; }\n"
            elif "bool callbackAborted_ = false;" in secure_header:
                getter = "  bool callbackAborted() const { return callbackAborted_; }\n"
            else:
                raise RuntimeError("Simulator SecureHttpClient callback state is missing")
            response_getter = re.search(r"(?m)^[ \t]*bool responseComplete\(\) const", secure_header)
            if response_getter:
                secure_header = secure_header[:response_getter.start()] + getter + secure_header[response_getter.start():]
            else:
                size_getter = re.search(r"(?m)^[ \t]*int getSize\(\)", secure_header)
                if not size_getter:
                    raise RuntimeError("Simulator SecureHttpClient response getter anchor missing")
                secure_header = secure_header[:size_getter.start()] + getter + secure_header[size_getter.start():]

        header_path.write_text(header, encoding="utf-8", newline="")
        secure_header_path.write_text(secure_header, encoding="utf-8", newline="")
        print("Patched simulator HTTP shim with bounded URL, headers, and callback helpers")
