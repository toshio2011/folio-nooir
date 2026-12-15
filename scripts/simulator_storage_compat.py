"""Patch the downloaded native simulator storage HAL with the device checked-read API."""

from pathlib import Path
import re

Import("env")  # noqa: F821 -- provided by PlatformIO


simulator_profile = str(env.get("PIOENV") or "")
if simulator_profile in (
    "simulator_x4",
    "simulator_x3",
    "simulator_x4pro_touch",
    "simulator_picco_touch",
):
    project_dir = Path(env.subst("$PROJECT_DIR"))
    simulator_dir = project_dir / ".pio" / "libdeps" / simulator_profile / "simulator"
    header_path = simulator_dir / "src" / "HalStorage.h"
    source_path = simulator_dir / "src" / "HalStorage.cpp"

    if not header_path.is_file() or not source_path.is_file():
        print("Simulator HalStorage compatibility: simulator dependency not installed yet")
    else:
        header = header_path.read_text(encoding="utf-8")
        source = source_path.read_text(encoding="utf-8")

        if "#include <ctime>" not in source:
            anchor = "#include <cstdlib>\n"
            if anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp time include anchor missing")
            source = source.replace(anchor, anchor + "#include <ctime>\n", 1)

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

        if "bool getModifyDateTime(uint16_t* date, uint16_t* time);" not in header:
            anchor = "  uint64_t fileSize64();\n"
            if anchor not in header:
                raise RuntimeError("Simulator HalStorage.h fileSize64 declaration missing")
            header = header.replace(
                anchor,
                anchor + "  bool getModifyDateTime(uint16_t* date, uint16_t* time);\n",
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
  const std::string root = crosspoint_simulator::storageRoot();
  struct statvfs info {};
  if (statvfs(root.c_str(), &info) != 0)
    return 0;
  return static_cast<uint64_t>(info.f_blocks) * static_cast<uint64_t>(info.f_frsize);
}
"""
            source = source.replace(method_anchor, method_anchor + method, 1)

        # Nooir's incremental EPUB section builder reads completed pages back
        # from the same live file handle before committing the finished cache.
        # The pinned simulator's openFileForWrite() used O_WRONLY, unlike the
        # production SdCardManager's O_RDWR handle, so its read-after-write
        # path failed with EBADF and surfaced as a truncated page record.
        write_open_anchor = (
            "bool HalStorage::openFileForWrite(const char *moduleName, const char *path,\n"
            "                                  HalFile &file) {\n"
            "  file = open(path, O_WRONLY | O_CREAT | O_TRUNC);\n"
            "  return file.isOpen();\n"
            "}"
        )
        write_open_compatible = (
            "bool HalStorage::openFileForWrite(const char *moduleName, const char *path,\n"
            "                                  HalFile &file) {\n"
            "  file = open(path, O_RDWR | O_CREAT | O_TRUNC);\n"
            "  return file.isOpen();\n"
            "}"
        )
        if write_open_anchor in source:
            source = source.replace(write_open_anchor, write_open_compatible, 1)
        else:
            write_method = re.search(
                r"bool HalStorage::openFileForWrite\(const char \*moduleName, const char \*path,\s*"
                r"HalFile &file\)\s*\{(?P<body>.*?)\n\}",
                source,
                re.DOTALL,
            )
            if not write_method:
                raise RuntimeError("Simulator HalStorage.cpp changed: write method missing")
            if "O_RDWR | O_CREAT | O_TRUNC" not in write_method.group("body"):
                if "O_WRONLY | O_CREAT | O_TRUNC" not in write_method.group("body"):
                    raise RuntimeError("Simulator HalStorage.cpp changed: write mode is not recognized")
                source = source[: write_method.start("body")] + write_method.group("body").replace(
                    "O_WRONLY | O_CREAT | O_TRUNC", "O_RDWR | O_CREAT | O_TRUNC", 1
                ) + source[write_method.end("body") :]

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


        # Plugin verification requires checked EOF and directory iteration.
        # Keep POSIX read/open/iteration errors visible through HalFile.
        if "bool hasError() const;" not in header:
            anchor = "  bool close();\\n"
            if anchor not in header:
                raise RuntimeError("Simulator HalStorage.h close declaration missing")
            header = header.replace(anchor, anchor + "  bool hasError() const;\\n", 1)

        if "bool HalFile::hasError() const" not in source:
            anchor = "  DIR *dir = nullptr;\\n"
            if anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp Impl directory field missing")
            source = source.replace(anchor, anchor + "  int lastError = 0;\\n", 1)
            replacements = [
                ("    fd = ::open(path.c_str(), flags, 0666);",
                 "    errno = 0;\\n    fd = ::open(path.c_str(), flags, 0666);\\n    if (fd < 0) lastError = errno ? errno : EIO;", "open"),
                ("    dir = opendir(p);",
                 "    errno = 0;\\n    dir = opendir(p);\\n    if (!dir) lastError = errno ? errno : EIO;", "opendir"),
                ("  if (!impl || impl->fd < 0)\\n    return -1;\\n  ssize_t n = ::read(impl->fd, buf, count);\\n  return (int)n;",
                 "  if (!impl) return -1;\\n  if (impl->fd < 0) {\\n    impl->lastError = EBADF;\\n    return -1;\\n  }\\n"
                 "  const ssize_t n = ::read(impl->fd, buf, count);\\n  if (n < 0) impl->lastError = errno ? errno : EIO;\\n  return static_cast<int>(n);", "read"),
                ("  if (!impl || impl->fd < 0)\\n    return -1;\\n  uint8_t c;\\n  return (::read(impl->fd, &c, 1) == 1) ? c : -1;",
                 "  if (!impl) return -1;\\n  if (impl->fd < 0) {\\n    impl->lastError = EBADF;\\n    return -1;\\n  }\\n  uint8_t c;\\n"
                 "  const ssize_t count = ::read(impl->fd, &c, 1);\\n  if (count < 0) {\\n    impl->lastError = errno ? errno : EIO;\\n    return -1;\\n  }\\n  return count == 1 ? c : -1;", "single-byte read"),
                ("    struct dirent *entry = readdir(impl->dir);\\n    if (!entry)\\n      return HalFile();",
                 "    errno = 0;\\n    struct dirent *entry = readdir(impl->dir);\\n    if (!entry) {\\n      if (errno != 0) impl->lastError = errno;\\n      return HalFile();\\n    }", "directory iteration"),
                ("    if (stat(childFsPath.c_str(), &st) != 0)\\n      continue;",
                 "    if (stat(childFsPath.c_str(), &st) != 0) {\\n      impl->lastError = errno ? errno : EIO;\\n      continue;\\n    }", "directory stat"),
                ("bool HalFile::sync() {\\n  if (!impl || impl->fd < 0)\\n    return false;\\n  return fsync(impl->fd) == 0;\\n}",
                 "bool HalFile::sync() {\\n  if (!impl) return false;\\n  if (impl->fd < 0) {\\n    impl->lastError = EBADF;\\n    return false;\\n  }\\n"
                 "  if (fsync(impl->fd) == 0) return true;\\n  impl->lastError = errno ? errno : EIO;\\n  return false;\\n}", "sync"),
            ]
            for old, new, label in replacements:
                if old not in source:
                    raise RuntimeError("Simulator HalStorage.cpp " + label + " anchor missing")
                source = source.replace(old, new, 1)

            close_old = ("bool HalFile::close() {\\n  if (!impl)\\n    return true;\\n  if (impl->dir) {\\n"
                         "    closedir(impl->dir);\\n    impl->dir = nullptr;\\n  }\\n  if (impl->fd >= 0) {\\n"
                         "    ::close(impl->fd);\\n    impl->fd = -1;\\n  }\\n  return true;\\n}")
            close_new = ("bool HalFile::close() {\\n  if (!impl) return true;\\n  bool ok = true;\\n  if (impl->dir) {\\n"
                         "    if (closedir(impl->dir) != 0) {\\n      impl->lastError = errno ? errno : EIO;\\n      ok = false;\\n"
                         "    }\\n    impl->dir = nullptr;\\n  }\\n  if (impl->fd >= 0) {\\n"
                         "    if (::close(impl->fd) != 0) {\\n      impl->lastError = errno ? errno : EIO;\\n      ok = false;\\n"
                         "    }\\n    impl->fd = -1;\\n  }\\n  return ok;\\n}")
            if close_old not in source:
                raise RuntimeError("Simulator HalStorage.cpp close anchor missing")
            source = source.replace(close_old, close_new, 1)
            anchor = "bool HalFile::isOpen() const {\\n"
            if anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp isOpen definition missing")
            source = source.replace(anchor, "bool HalFile::hasError() const { return !impl || impl->lastError != 0; }\\n" + anchor, 1)

        if "bool HalFile::getModifyDateTime(" not in source:
            anchor = "uint64_t HalFile::fileSize64() { return size(); }\n"
            if anchor not in source:
                raise RuntimeError("Simulator HalStorage.cpp fileSize64 definition missing")
            implementation = """bool HalFile::getModifyDateTime(uint16_t* date, uint16_t* time) {
  if (!impl || impl->fd < 0 || !date || !time)
    return false;
  struct stat info {};
  if (fstat(impl->fd, &info) != 0)
    return false;
  const std::time_t modified = static_cast<std::time_t>(info.st_mtime);
  std::tm local {};
  if (!localtime_r(&modified, &local))
    return false;
  const int year = local.tm_year + 1900;
  if (year < 1980 || year > 2107)
    return false;
  *date = static_cast<uint16_t>(((year - 1980) << 9) | ((local.tm_mon + 1) << 5) | local.tm_mday);
  *time = static_cast<uint16_t>((local.tm_hour << 11) | (local.tm_min << 5) | (local.tm_sec / 2));
  return true;
}
"""
            source = source.replace(anchor, anchor + implementation, 1)

        header_path.write_text(header, encoding="utf-8", newline="")
        source_path.write_text(source, encoding="utf-8", newline="")
        print("Patched simulator HalStorage read/write and checked-read, capacity, and timestamp compatibility")
