"""Add small Arduino String compatibility methods to the simulator shim.

This is a host-only compatibility extension.  It uses ASCII case folding,
which matches the Arduino String API's practical semantics for HTTP/status
tokens and response-body conversions. It does not change the device String
implementation.
"""

from pathlib import Path


Import("env")  # noqa: F821  -- provided by PlatformIO


simulator_env = str(env.get("PIOENV") or "")

if simulator_env in (
    "simulator_x4", "simulator_x3", "simulator_x4pro", "simulator_x4classic",
    "simulator_nooir167_x4pro", "simulator_nooir167_x4classic",
    "simulator_nooir167_x4classic_cff",
):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    string_path = (
        project_dir
        / ".pio"
        / "libdeps"
        / simulator_env
        / "simulator"
        / "src"
        / "WString.h"
    )

    if not string_path.is_file():
        print("Simulator String compatibility: simulator dependency not installed yet")
    else:
        text = string_path.read_text(encoding="utf-8")
        if "equalsIgnoreCase" not in text:
            text = text.replace(
                "#include <cstdint>\n#include <cstring>\n",
                "#include <cctype>\n#include <cstdint>\n#include <cstring>\n",
                1,
            )
            anchor = "  bool equals(const char *other) const { return s == (other ? other : \"\"); }\n"
            if anchor not in text:
                print("Simulator String compatibility: equals API shape changed; leaving it unchanged")
            else:
                methods = """  bool equalsIgnoreCase(const String &other) const {
    return equalsIgnoreCase(other.c_str());
  }
  bool equalsIgnoreCase(const char *other) const {
    if (!other || s.size() != std::strlen(other))
      return false;
    for (size_t i = 0; i < s.size(); ++i) {
      const unsigned char lhs = static_cast<unsigned char>(s[i]);
      const unsigned char rhs = static_cast<unsigned char>(other[i]);
      if (std::tolower(lhs) != std::tolower(rhs))
        return false;
    }
    return true;
  }
"""
                text = text.replace(anchor, anchor + methods, 1)
                string_path.write_text(text, encoding="utf-8", newline="")
                print("Patched simulator String with equalsIgnoreCase")
        else:
            print("Simulator String already provides equalsIgnoreCase")

        clear_method = "  void clear() { s.clear(); readPos = 0; }\n"
        if text.count(clear_method) > 1:
            text = text.replace(clear_method, "", text.count(clear_method) - 1)
            string_path.write_text(text, encoding="utf-8", newline="")
            print("Removed duplicate simulator String clear shim")
        if "void clear()" not in text:
            anchor = "  bool isEmpty() const { return s.empty(); }\n"
            if anchor not in text:
                print("Simulator String compatibility: isEmpty API shape changed; leaving clear unchanged")
            else:
                text = text.replace(anchor, anchor + clear_method, 1)
                string_path.write_text(text, encoding="utf-8", newline="")
                print("Patched simulator String with clear")

        if "operator std::string() const" not in text:
            anchor = "  const char *c_str() const { return s.c_str(); }\n"
            if anchor not in text:
                print("Simulator String compatibility: c_str API shape changed; leaving conversion unchanged")
            else:
                text = text.replace(
                    anchor,
                    anchor + "  operator std::string() const { return s; }\n",
                    1,
                )
                string_path.write_text(text, encoding="utf-8", newline="")
                print("Patched simulator String with std::string conversion")
