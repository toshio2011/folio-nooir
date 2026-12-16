#include "HalStarDictPackageInstaller.h"

#include <HalStorage.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string_view>

#include "DictZip.h"
#include "util/StringUtils.h"

namespace StarDictZipPackage {
namespace {
constexpr char kRoot[] = "/.dictionaries";
constexpr char kVisibleRoot[] = "/dictionaries";
constexpr uint32_t kMaxDictBytes = 128u * 1024u * 1024u;

bool safePathComponent(const char* value) {
  if (!value || !*value || value[0] == '.') return false;
  for (const unsigned char c : std::string_view(value)) {
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
          c == '.'))
      return false;
  }
  return true;
}

bool makePath(char* output, const size_t capacity, const char* directory, const char* file) {
  if (!safePathComponent(file)) return false;
  const int length = std::snprintf(output, capacity, "%s/%s", directory, file);
  return length > 0 && static_cast<size_t>(length) < capacity;
}

bool allowedStagedName(const char* name) {
  const size_t length = std::strlen(name);
  const char* suffixes[] = {".idx", ".dict", ".dict.dz", ".ifo", ".syn"};
  for (const char* suffix : suffixes) {
    const size_t suffixLength = std::strlen(suffix);
    if (length > suffixLength && std::strcmp(name + length - suffixLength, suffix) == 0) {
      char stem[97];
      const size_t stemLength = length - suffixLength;
      if (!stemLength || stemLength >= sizeof(stem)) return false;
      std::memcpy(stem, name, stemLength);
      stem[stemLength] = '\0';
      return safePathComponent(stem);
    }
  }
  return false;
}

bool removeStage(HalStorage& storage, const char* path) {
  auto directory = storage.open(path);
  if (!directory) return true;
  if (!directory.isDirectory()) return false;
  char name[128];
  while (true) {
    auto child = directory.openNextFile();
    if (!child) break;
    const size_t length = child.getName(name, sizeof(name));
    const bool regular = !child.isDirectory();
    const bool childClosed = child.close();
    if (!childClosed || !regular || length == 0 || length >= sizeof(name) || !allowedStagedName(name)) {
      directory.close();
      return false;
    }
    char filePath[256];
    if (!makePath(filePath, sizeof(filePath), path, name) || !storage.remove(filePath)) {
      directory.close();
      return false;
    }
  }
  if (!directory.close()) return false;
  return storage.rmdir(path);
}

bool parseDeclaredValue(const char* info, const char* key, uint32_t& value) {
  const size_t keyLength = std::strlen(key);
  const char* line = info;
  while (line && *line) {
    const char* end = std::strchr(line, '\n');
    size_t length = end ? static_cast<size_t>(end - line) : std::strlen(line);
    if (length && line[length - 1] == '\r') --length;
    if (length > keyLength && std::memcmp(line, key, keyLength) == 0 && line[keyLength] == '=') {
      uint64_t parsed = 0;
      for (size_t i = keyLength + 1; i < length; ++i) {
        if (line[i] < '0' || line[i] > '9') return false;
        const uint64_t digit = static_cast<uint64_t>(line[i] - '0');
        if (parsed > (UINT32_MAX - digit) / 10) return false;
        parsed = parsed * 10 + digit;
      }
      value = static_cast<uint32_t>(parsed);
      return true;
    }
    line = end ? end + 1 : nullptr;
  }
  return false;
}

uint32_t readBe32(const uint8_t* value) {
  return (static_cast<uint32_t>(value[0]) << 24) | (static_cast<uint32_t>(value[1]) << 16) |
         (static_cast<uint32_t>(value[2]) << 8) | static_cast<uint32_t>(value[3]);
}

bool validateIndex(HalFile& index, const uint64_t dataBytes, uint32_t& count) {
  const uint64_t fileSize = index.fileSize64();
  if (!fileSize || fileSize > kMaxIndexBytes || !index.seekSet(0)) return false;
  uint8_t input[kIoChunkBytes];
  uint8_t metadata[8]{};
  char word[256]{};
  char previous[256]{};
  size_t wordLength = 0;
  size_t metadataLength = 0;
  bool readingWord = true;
  count = 0;
  uint64_t processed = 0;

  while (processed < fileSize) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(sizeof(input), fileSize - processed));
    const int received = index.read(input, requested);
    if (received != static_cast<int>(requested)) return false;
    processed += requested;
    for (size_t i = 0; i < requested; ++i) {
      const uint8_t byte = input[i];
      if (readingWord) {
        if (byte != 0) {
          if (wordLength + 1 >= sizeof(word)) return false;
          word[wordLength++] = static_cast<char>(byte);
          continue;
        }
        if (wordLength == 0) return false;
        word[wordLength] = '\0';
        readingWord = false;
        metadataLength = 0;
        continue;
      }
      metadata[metadataLength++] = byte;
      if (metadataLength == sizeof(metadata)) {
        const uint32_t offset = readBe32(metadata);
        const uint32_t length = readBe32(metadata + 4);
        if (offset > dataBytes || length > dataBytes - offset ||
            (count && StringUtils::asciiCaseCmp(previous, word) >= 0))
          return false;
        std::memcpy(previous, word, wordLength + 1);
        wordLength = 0;
        if (count == UINT32_MAX) return false;
        ++count;
        metadataLength = 0;
        readingWord = true;
      }
    }
  }
  return readingWord && wordLength == 0 && metadataLength == 0 && count != 0;
}

bool validateSynonyms(HalFile& synonyms, const uint32_t wordCount) {
  const uint64_t fileSize = synonyms.fileSize64();
  if (fileSize > kMaxSynonymBytes || !synonyms.seekSet(0)) return false;
  uint8_t input[kIoChunkBytes];
  uint8_t indexBytes[4]{};
  char word[256]{};
  size_t wordLength = 0;
  size_t indexLength = 0;
  bool readingWord = true;
  uint64_t processed = 0;
  while (processed < fileSize) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(sizeof(input), fileSize - processed));
    const int received = synonyms.read(input, requested);
    if (received != static_cast<int>(requested)) return false;
    processed += requested;
    for (size_t i = 0; i < requested; ++i) {
      const uint8_t byte = input[i];
      if (readingWord) {
        if (byte != 0) {
          if (wordLength + 1 >= sizeof(word)) return false;
          word[wordLength++] = static_cast<char>(byte);
        } else {
          if (!wordLength) return false;
          word[wordLength] = '\0';
          readingWord = false;
          indexLength = 0;
        }
      } else {
        indexBytes[indexLength++] = byte;
        if (indexLength == sizeof(indexBytes)) {
          if (readBe32(indexBytes) >= wordCount) return false;
          wordLength = 0;
          indexLength = 0;
          readingWord = true;
        }
      }
    }
  }
  return readingWord && wordLength == 0 && indexLength == 0;
}

class HalArchive final : public ArchiveReader {
 public:
  explicit HalArchive(HalFile& file) : file_(file) {}
  uint64_t size() const override { return file_.fileSize64(); }
  bool readAt(const uint64_t offset, void* output, const size_t bytes) override {
    return output && file_.seek64(offset) && file_.read(output, bytes) == static_cast<int>(bytes);
  }
  bool finish() override { return file_.close(); }

 private:
  HalFile& file_;
};

class HalStore final : public InstallStore {
 public:
  explicit HalStore(HalStorage& storage) : storage_(storage) {}

  bool targetExists(const char* id) override {
    char visiblePath[128];
    const int length = id ? std::snprintf(visiblePath, sizeof(visiblePath), "%s/%s", kVisibleRoot, id) : -1;
    return makeDirectories(id) && length > 0 && static_cast<size_t>(length) < sizeof(visiblePath) &&
           (storage_.exists(livePath_) || storage_.exists(visiblePath));
  }

  bool begin(const Plan& plan) override {
    char visiblePath[128];
    const int length = std::snprintf(visiblePath, sizeof(visiblePath), "%s/%s", kVisibleRoot, plan.id);
    if (!makeDirectories(plan.id) || length <= 0 || static_cast<size_t>(length) >= sizeof(visiblePath) ||
        storage_.exists(livePath_) || storage_.exists(visiblePath))
      return false;
    if (storage_.exists(stagePath_) && !removeStage(storage_, stagePath_)) return false;
    return storage_.mkdir(stagePath_);
  }

  bool openMember(const Member& member) override {
    if (active_) return false;
    char path[256];
    if (!makePath(path, sizeof(path), stagePath_, member.name)) return false;
    active_ = storage_.openFileForWrite("DICT", path, file_);
    expectedBytes_ = member.size;
    return active_;
  }

  bool write(const uint8_t* bytes, const size_t length) override {
    return active_ && bytes && file_.write(bytes, length) == length;
  }

  bool finishMember(const Member& member) override {
    if (!active_ || member.size != expectedBytes_) return false;
    const bool synced = file_.sync();
    const bool sized = file_.fileSize64() == expectedBytes_;
    const bool closed = file_.close();
    active_ = false;
    return synced && sized && closed;
  }

  bool validate(const Plan& plan) override {
    if (active_ || plan.infoMember == 0xff || plan.indexMember == 0xff || plan.dataMember == 0xff) return false;
    const Member& infoMember = plan.members[plan.infoMember];
    const Member& indexMember = plan.members[plan.indexMember];
    const Member& dataMember = plan.members[plan.dataMember];
    char path[256];
    if (!makePath(path, sizeof(path), stagePath_, infoMember.name)) return false;
    HalFile infoFile;
    if (!storage_.openFileForRead("DICT", path, infoFile)) return false;
    auto info = std::unique_ptr<char[]>(new (std::nothrow) char[kMaxInfoBytes + 1]);
    if (!info) {
      infoFile.close();
      return false;
    }
    const int infoBytes = infoFile.read(info.get(), infoMember.size);
    const bool infoClosed = infoFile.close();
    if (infoBytes != static_cast<int>(infoMember.size) || !infoClosed) return false;
    info[infoMember.size] = '\0';
    uint32_t declaredIndexBytes = 0, declaredWords = 0;
    constexpr char kInfoHeader[] = "StarDict's dict ifo file";
    const bool hasOffsetBits = std::strstr(info.get(), "idxoffsetbits=") != nullptr;
    uint32_t offsetBits = 32;
    if (std::strncmp(info.get(), kInfoHeader, sizeof(kInfoHeader) - 1) != 0 || !std::strstr(info.get(), "version=") ||
        !parseDeclaredValue(info.get(), "idxfilesize", declaredIndexBytes) || declaredIndexBytes != indexMember.size ||
        !parseDeclaredValue(info.get(), "wordcount", declaredWords) ||
        (hasOffsetBits && (!parseDeclaredValue(info.get(), "idxoffsetbits", offsetBits) || offsetBits != 32)))
      return false;

    uint64_t dataSize = 0;
    if (!makePath(path, sizeof(path), stagePath_, dataMember.name)) return false;
    HalFile dataFile;
    if (!storage_.openFileForRead("DICT", path, dataFile)) return false;
    if (std::strstr(dataMember.name, ".dict.dz")) {
      DictZip::Info dictZip;
      const bool parsed = DictZip::parse(dataFile, &dictZip);
      dataSize = dictZip.totalSize;
      const bool closed = dataFile.close();
      if (!parsed || !dictZip.valid || !closed) return false;
    } else {
      dataSize = dataFile.fileSize64();
      if (!dataFile.close()) return false;
    }
    if (dataSize > kMaxDictBytes || dataSize == 0) return false;

    if (!makePath(path, sizeof(path), stagePath_, indexMember.name)) return false;
    HalFile indexFile;
    if (!storage_.openFileForRead("DICT", path, indexFile)) return false;
    uint32_t wordCount = 0;
    const bool indexValid = validateIndex(indexFile, dataSize, wordCount);
    const bool indexClosed = indexFile.close();
    if (!indexValid || !indexClosed || wordCount != declaredWords) return false;

    if (plan.synonymMember != 0xff) {
      if (!makePath(path, sizeof(path), stagePath_, plan.members[plan.synonymMember].name)) return false;
      HalFile synonyms;
      if (!storage_.openFileForRead("DICT", path, synonyms)) return false;
      const bool valid = validateSynonyms(synonyms, wordCount);
      const bool closed = synonyms.close();
      if (!valid || !closed) return false;
    }
    return true;
  }

  bool publish(const Plan&) override { return !storage_.exists(livePath_) && storage_.rename(stagePath_, livePath_); }

  bool rollback(const Plan&) override {
    bool ok = true;
    if (active_) {
      ok = file_.close();
      active_ = false;
    }
    if (storage_.exists(stagePath_)) ok = removeStage(storage_, stagePath_) && ok;
    return ok;
  }

 private:
  bool makeDirectories(const char* id) {
    if (!id || std::strlen(id) >= 49) return false;
    const int live = std::snprintf(livePath_, sizeof(livePath_), "%s/%s", kRoot, id);
    const int stage = std::snprintf(stagePath_, sizeof(stagePath_), "%s/.%s.installing", kRoot, id);
    if (live <= 0 || static_cast<size_t>(live) >= sizeof(livePath_) || stage <= 0 ||
        static_cast<size_t>(stage) >= sizeof(stagePath_))
      return false;
    return storage_.exists(kRoot) || storage_.mkdir(kRoot);
  }

  HalStorage& storage_;
  char livePath_[128]{};
  char stagePath_[128]{};
  HalFile file_;
  uint32_t expectedBytes_ = 0;
  bool active_ = false;
};

}  // namespace

Result installFromSd(HalStorage& storage, const char* archivePath, const char* id, const ProgressFn progress,
                     void* progressContext) {
  if (!archivePath || !*archivePath) return Result::InvalidArchive;
  HalFile archiveFile;
  if (!storage.openFileForRead("DICT", archivePath, archiveFile)) return Result::StorageError;
  HalArchive archive(archiveFile);
  HalStore store(storage);
  return install(archive, store, id, progress, progressContext);
}

}  // namespace StarDictZipPackage
