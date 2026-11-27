"""Patch the downloaded native simulator storage HAL with the device checked-read API."""

from pathlib import Path

Import("env")  # noqa: F821 -- provided by PlatformIO


if str(env.get("PIOENV") or "") in ("simulator_x4", "simulator_x3"):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    simulator_dir = project_dir / ".pio" / "libdeps" / str(env.get("PIOENV")) / "simulator"
    header_path = simulator_dir / "src" / "HalStorage.h"
    source_path = simulator_dir / "src" / "HalStorage.cpp"

    if not header_path.is_file() or not source_path.is_file():
        print("Simulator HalStorage compatibility: simulator dependency not installed yet")
    else:
        header = header_path.read_text(encoding="utf-8")
        source = source_path.read_text(encoding="utf-8")

        if "uint64_t cardCapacityBytes() const;" not in header:
            anchor = "  bool ready() const;\n"
            if anchor not in header:
                raise RuntimeError("Simulator HalStorage.h changed: ready declaration missing")
            header = header.replace(anchor, anchor + "  uint64_t cardCapacityBytes() const;\n", 1)

        if "enum class HalStorageReadStatus" not in header:
            anchor = "class HalFile;\n"
            if anchor not in header:
                raise RuntimeError("Simulator HalStorage.h changed: HalFile declaration missing")
            header = header.replace(
                anchor,
                anchor + "\nenum class HalStorageReadStatus : uint8_t { Success, NotFound, ParentMissing, Unavailable, IoError, TooLarge };\n",
                1,
            )

        if "readFileChecked(" not in header:
            anchor = "  String readFile(const char *path);\n"
            if anchor not in header:
                raise RuntimeError("Simulator HalStorage.h changed: readFile declaration missing")
            header = header.replace(
                anchor,
                anchor + "  HalStorageReadStatus readFileChecked(const char *path, String &content, size_t maxBytes = 65536);\n",
                1,
            )

        if "HalStorage::cardCapacityBytes() const" not in source:
            include_anchor = "#include <sys/stat.h>\n"
            if "#include <sys/statvfs.h>" not in source:
                if include_anchor not in source:
                    raise RuntimeError("Simulator HalStorage.cpp changed: stat include missing")
                source = source.replace(include_anchor, include_anchor + "#include <sys/statvfs.h>\n", 1)
            method_anchor = "bool HalStorage::ready() const { return true; }\n"
            if method_anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp changed: ready definition missing")
            method = """uint64_t HalStorage::cardCapacityBytes() const {
  const std::string root = configuredStorageRoot();
  struct statvfs info {};
  if (statvfs(root.c_str(), &info) != 0)
    return 0;
  return static_cast<uint64_t>(info.f_blocks) * static_cast<uint64_t>(info.f_frsize);
}
"""
            source = source.replace(method_anchor, method_anchor + method, 1)

        if "HalStorage::readFileChecked(" not in source:
            anchor = "bool HalStorage::readFileToStream(const char *path, Print &out,\n"
            if anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp changed: readFileToStream definition missing")
            implementation = r"""HalStorageReadStatus HalStorage::readFileChecked(const char *path, String &content,
                                                    size_t maxBytes) {
  content = String("");
  if (!ready())
    return HalStorageReadStatus::Unavailable;
  if (!path || !*path)
    return HalStorageReadStatus::IoError;

  const std::string full = resolveStoragePath(path);
  if (full.empty())
    return HalStorageReadStatus::IoError;

  HalFile file = open(path, O_RDONLY);
  if (!file) {
    struct stat fileInfo {};
    if (stat(full.c_str(), &fileInfo) == 0)
      return HalStorageReadStatus::IoError;
    if (errno != ENOENT && errno != ENOTDIR)
      return HalStorageReadStatus::IoError;

    const size_t slash = full.find_last_of('/');
    const std::string parent = slash == std::string::npos ? "." : full.substr(0, slash);
    struct stat parentInfo {};
    if (stat(parent.c_str(), &parentInfo) == 0) {
      if (!S_ISDIR(parentInfo.st_mode))
        return HalStorageReadStatus::IoError;
      return HalStorageReadStatus::NotFound;
    }
    if (errno == ENOENT || errno == ENOTDIR)
      return HalStorageReadStatus::ParentMissing;
    return HalStorageReadStatus::IoError;
  }

  const uint64_t fileSize = file.fileSize64();
  if (fileSize > maxBytes)
    return HalStorageReadStatus::TooLarge;

  std::string bytes(static_cast<size_t>(fileSize), '\0');
  size_t offset = 0;
  while (offset < bytes.size()) {
    const size_t remaining = bytes.size() - offset;
    const size_t chunk = remaining < 4096 ? remaining : 4096;
    const int count = file.read(&bytes[offset], chunk);
    if (count <= 0 || static_cast<size_t>(count) > chunk)
      return HalStorageReadStatus::IoError;
    offset += static_cast<size_t>(count);
  }

  char extra = 0;
  if (file.read(&extra, 1) != 0)
    return HalStorageReadStatus::IoError;
  content = String(bytes.c_str());
  return HalStorageReadStatus::Success;
}

"""
            source = source.replace(anchor, implementation + anchor, 1)

        header_path.write_text(header, encoding="utf-8", newline="")
        source_path.write_text(source, encoding="utf-8", newline="")
        print("Patched simulator HalStorage with Nooir bounded-read and capacity helpers")
