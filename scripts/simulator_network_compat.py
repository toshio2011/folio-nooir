"""Fill small application API gaps in the native simulator HAL."""

from pathlib import Path
import re

Import("env")  # noqa: F821 -- provided by PlatformIO


def add_after(text, anchor, addition, description):
    if addition.strip() in text:
        return text
    if anchor not in text:
        raise RuntimeError(f"Simulator network compatibility: missing {description} anchor")
    return text.replace(anchor, anchor + addition, 1)


if str(env.get("PIOENV") or "") in (
    "simulator_x4",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    simulator_dir = project_dir / ".pio" / "libdeps" / str(env.get("PIOENV")) / "simulator" / "src"
    client_header = simulator_dir / "NetworkClient.h"
    client_source = simulator_dir / "NetworkClient.cpp"
    server_header = simulator_dir / "WebServer.h"
    wifi_header = simulator_dir / "WiFi.h"
    serial_header = simulator_dir / "HardwareSerial.h"
    gpio_header = simulator_dir / "HalGPIO.h"
    stubs_source = simulator_dir / "firmware_link_stubs.cpp"
    paths = (client_header, client_source, server_header, wifi_header, serial_header, gpio_header, stubs_source)

    if not all(path.is_file() for path in paths):
        print("Simulator network compatibility: simulator dependency not installed yet")
    else:
        client_h = client_header.read_text(encoding="utf-8")
        client_cpp = client_source.read_text(encoding="utf-8")
        server_h = server_header.read_text(encoding="utf-8")
        wifi_h = wifi_header.read_text(encoding="utf-8")
        serial_h = serial_header.read_text(encoding="utf-8")
        gpio_h = gpio_header.read_text(encoding="utf-8")
        stubs_cpp = stubs_source.read_text(encoding="utf-8")

        client_h = add_after(
            client_h,
            "  virtual size_t write(const uint8_t *buf, size_t size);\n",
            "  virtual size_t write(const char *str, size_t size) {\n"
            "    return write(reinterpret_cast<const uint8_t *>(str), size);\n"
            "  }\n",
            "NetworkClient::write buffer overload",
        )
        client_h = add_after(
            client_h,
            "  virtual uint8_t connected();\n",
            "  int fd() const;\n",
            "NetworkClient::connected",
        )
        if "int NetworkClient::fd() const" not in client_cpp:
            connected_definition = re.search(
                r"(?m)^uint8_t NetworkClient::connected\(\)\s*\{[^\n]*\}", client_cpp
            )
            if not connected_definition:
                connected_definition = re.search(
                    r"(?m)^uint8_t NetworkClient::connected\(\)\s*\{.*?^\}", client_cpp, re.DOTALL
                )
            if not connected_definition:
                raise RuntimeError("Simulator network compatibility: NetworkClient::connected definition missing")
            fd_definition = (
                "\nint NetworkClient::fd() const {\n"
                "  return impl_ && simSocketValid(impl_->fd) ? impl_->fd : -1;\n"
                "}\n"
            )
            client_cpp = client_cpp[:connected_definition.end()] + fd_definition + client_cpp[connected_definition.end():]
        server_h = add_after(
            server_h,
            "  NetworkClient client();\n",
            r'''  void chunkResponseBegin(const char *contentType) {
    sendHeader("Transfer-Encoding", "chunked");
    setContentLength(CONTENT_LENGTH_UNKNOWN);
    send(200, contentType, "");
  }
  void chunkResponseEnd() {
    NetworkClient activeClient = client();
    activeClient.write("0\r\n\r\n");
  }
''',
            "WebServer::client",
        )

        event_declarations = (
            "using arduino_event_id_t = int;\n"
            "constexpr arduino_event_id_t ARDUINO_EVENT_WIFI_STA_GOT_IP = 1;\n"
            "constexpr arduino_event_id_t ARDUINO_EVENT_WIFI_STA_DISCONNECTED = 2;\n"
        )
        wifi_h = wifi_h.replace(event_declarations, "")
        mode_marker = "\nenum wifi_mode_t {\n"
        if mode_marker not in wifi_h:
            raise RuntimeError("Simulator network compatibility: WiFi mode enum missing")
        wifi_h = wifi_h.replace(
            mode_marker,
            "\n" + event_declarations + mode_marker.lstrip("\n"),
            1,
        )
        class_start = wifi_h.find("class WiFiClass")
        public_index = wifi_h.find("public:\n", class_start)
        if class_start < 0 or public_index < 0:
            raise RuntimeError("Simulator network compatibility: WiFiClass public section missing")
        event_method = (
            "  template <typename Callback>\n"
            "  void onEvent(Callback callback, arduino_event_id_t eventId) {\n"
            "    (void)callback;\n"
            "    (void)eventId;\n"
            "  }\n"
        )
        if not re.search(r"\bvoid\s+onEvent\s*\(", wifi_h):
            insert_at = public_index + len("public:\n")
            wifi_h = wifi_h[:insert_at] + event_method + wifi_h[insert_at:]

        if "verifyPowerButtonWakeup(uint16_t requiredDurationMs, bool shortPressAllowed)" not in gpio_h:
            gpio_h = add_after(
                gpio_h,
                "  bool verifyPowerButtonWakeup();\n",
                "  bool verifyPowerButtonWakeup(uint16_t requiredDurationMs, bool shortPressAllowed) {\n"
                "    (void)requiredDurationMs;\n"
                "    (void)shortPressAllowed;\n"
                "    return verifyPowerButtonWakeup();\n"
                "  }\n",
                "HalGPIO power-button verification overload",
            )

        serial_h = add_after(
            serial_h,
            "#include <cstdio>\n",
            "#include <cstdarg>\n",
            "HardwareSerial cstdio include",
        )
        serial_h = add_after(
            serial_h,
            "  operator bool() const { return true; }\n",
            "  int vprintf(const char *format, va_list args) {\n"
            "    if (!format) return 0;\n"
            "    char buffer[1024];\n"
            "    const int count = std::vsnprintf(buffer, sizeof(buffer), format, args);\n"
            "    if (count > 0) std::cerr << buffer;\n"
            "    return count;\n"
            "  }\n",
            "HardwareSerial boolean conversion",
        )

        # The pinned simulator link stub also contains optional LCP symbols,
        # but the C3 SDK profile can lack both headers. Keep those definitions
        # when the profile provides them and leave the generic protected-book
        # fallback below available in either case.
        if "NOOIR_SIM_HAS_LCP_LICENSE" not in stubs_cpp:
            lcp_headers = "#include <Crypto.h>\n#include <LcpLicense.h>\n"
            namespace_start = "namespace freeink::content {\n"
            namespace_end = "}  // namespace freeink::content\n"
            if (
                lcp_headers not in stubs_cpp
                or namespace_start not in stubs_cpp
                or namespace_end not in stubs_cpp
            ):
                raise RuntimeError("Simulator LCP link-stub anchors missing")
            guarded_headers = (
                "#if defined(__has_include) && __has_include(<Crypto.h>) && __has_include(<LcpLicense.h>)\n"
                "#define NOOIR_SIM_HAS_LCP_LICENSE\n"
                "#include <Crypto.h>\n"
                "#include <LcpLicense.h>\n"
                "#endif\n"
            )
            stubs_cpp = stubs_cpp.replace(lcp_headers, guarded_headers, 1)
            stubs_cpp = stubs_cpp.replace(
                namespace_start, "#ifdef NOOIR_SIM_HAS_LCP_LICENSE\n" + namespace_start, 1
            )
            stubs_cpp = stubs_cpp.replace(namespace_end, namespace_end + "#endif\n", 1)

        serial_stub_start = "// ---------------------------------------------------------------------------\n// MySerialImpl\n"
        serial_stub_end = "// ---------------------------------------------------------------------------\n// uzlib checksum stubs\n"
        if serial_stub_start in stubs_cpp:
            start = stubs_cpp.index(serial_stub_start)
            end = stubs_cpp.find(serial_stub_end, start)
            if end < 0:
                raise RuntimeError("Simulator firmware link stubs MySerialImpl section is unterminated")
            stubs_cpp = stubs_cpp[:start] + stubs_cpp[end:]

        client_header.write_text(client_h, encoding="utf-8", newline="")
        client_source.write_text(client_cpp, encoding="utf-8", newline="")
        server_header.write_text(server_h, encoding="utf-8", newline="")
        wifi_header.write_text(wifi_h, encoding="utf-8", newline="")
        serial_header.write_text(serial_h, encoding="utf-8", newline="")
        gpio_header.write_text(gpio_h, encoding="utf-8", newline="")
        stubs_source.write_text(stubs_cpp, encoding="utf-8", newline="")
        print("Patched simulator Wi-Fi, GPIO, LCP, TCP, chunked-response, and serial APIs")
