"""Fill the small current-network API gaps in the native simulator HAL."""

from pathlib import Path
import re

Import("env")  # noqa: F821 -- provided by PlatformIO


def add_after(text, anchor, addition, description):
    if addition.strip() in text:
        return text
    if anchor not in text:
        raise RuntimeError(f"Simulator network compatibility: missing {description} anchor")
    return text.replace(anchor, anchor + addition, 1)


simulator_profile = str(env.get("PIOENV") or "")
if simulator_profile in (
    "simulator_x4",
    "simulator_x4classic",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    simulator_dir = project_dir / ".pio" / "libdeps" / simulator_profile / "simulator" / "src"
    client_header = simulator_dir / "NetworkClient.h"
    client_source = simulator_dir / "NetworkClient.cpp"
    server_header = simulator_dir / "WebServer.h"
    wifi_header = simulator_dir / "WiFi.h"
    gpio_header = simulator_dir / "HalGPIO.h"
    serial_header = simulator_dir / "HardwareSerial.h"
    stubs_source = simulator_dir / "firmware_link_stubs.cpp"
    paths = (client_header, client_source, server_header, wifi_header, gpio_header, serial_header, stubs_source)

    if not all(path.is_file() for path in paths):
        print("Simulator network compatibility: simulator dependency not installed yet")
    else:
        client_h = client_header.read_text(encoding="utf-8")
        client_cpp = client_source.read_text(encoding="utf-8")
        server_h = server_header.read_text(encoding="utf-8")
        wifi_h = wifi_header.read_text(encoding="utf-8")
        gpio_h = gpio_header.read_text(encoding="utf-8")
        serial_h = serial_header.read_text(encoding="utf-8")
        stubs_cpp = stubs_source.read_text(encoding="utf-8")

        # Protected-book import is intentionally unsupported by the native
        # simulator. Keep its existing failure stub without requiring the
        # device-only LcpLicense definition in the simulator dependency tree.
        stubs_cpp = stubs_cpp.replace("#include <LcpLicense.h>\n", "")
        lcp_namespace = "namespace freeink::content {\n"
        if "struct LcpLicense;" not in stubs_cpp:
            if lcp_namespace not in stubs_cpp:
                raise RuntimeError("Simulator content compatibility: content namespace missing")
            stubs_cpp = stubs_cpp.replace(
                lcp_namespace,
                lcp_namespace + "\nstruct LcpLicense;\n",
                1,
            )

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
            connected = re.search(r"uint8_t NetworkClient::connected\(\)\s*\{[^}]*\}\s*", client_cpp)
            if not connected:
                raise RuntimeError("Simulator network compatibility: NetworkClient::connected definition missing")
            fd_method = (
                "\nint NetworkClient::fd() const {\n"
                "  return impl_ && simSocketValid(impl_->fd) ? static_cast<int>(impl_->fd) : -1;\n"
                "}\n"
            )
            client_cpp = client_cpp[: connected.end()] + fd_method + client_cpp[connected.end() :]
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
        # Current application calls bind to a non-const WiFi callback by value.
        # The pinned simulator's empty forwarding-reference overload is
        # ambiguous with that overload on GCC 13. Remove only that redundant
        # no-op overload; the callback is still accepted by the by-value shim.
        rvalue_on_event = re.compile(
            r"\s*template\s*<\s*typename\s+Callback\s*>\s*"
            r"void onEvent\(Callback\s*&&,\s*arduino_event_id_t\)\s*\{\s*\}"
        )
        wifi_h, removed_event_overloads = rvalue_on_event.subn("", wifi_h)
        if removed_event_overloads > 1:
            raise RuntimeError("Simulator network compatibility: unexpected WiFi onEvent overload count")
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
        if "void onEvent(Callback callback" not in wifi_h:
            insert_at = public_index + len("public:\n")
            wifi_h = wifi_h[:insert_at] + event_method + wifi_h[insert_at:]

        # The current firmware passes the configured press duration and
        # short-press policy. Hardware wake verification is not simulated, so
        # the host adapter accepts that wake without altering firmware APIs.
        gpio_h = add_after(
            gpio_h,
            "  bool verifyPowerButtonWakeup();\n",
            "  bool verifyPowerButtonWakeup(uint16_t durationMs, bool shortPressSleeps) {\n"
            "    (void)durationMs;\n"
            "    (void)shortPressSleeps;\n"
            "    return true;\n"
            "  }\n",
            "HalGPIO::verifyPowerButtonWakeup",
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
        gpio_header.write_text(gpio_h, encoding="utf-8", newline="")
        serial_header.write_text(serial_h, encoding="utf-8", newline="")
        stubs_source.write_text(stubs_cpp, encoding="utf-8", newline="")
        print("Patched simulator Wi-Fi, TCP, chunked-response, and serial APIs")
