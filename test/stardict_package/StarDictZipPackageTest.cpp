#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "HalStarDictPackageInstaller.h"
#include "HalStorage.h"
#include "StarDictZipPackage.h"

namespace {
using StarDictZipPackage::InstallStore;
using StarDictZipPackage::Member;
using StarDictZipPackage::Plan;
using StarDictZipPackage::Result;

struct File {
  std::string name;
  std::string bytes;
};

void put16(std::vector<uint8_t>& out, const uint16_t value) {
  out.push_back(static_cast<uint8_t>(value));
  out.push_back(static_cast<uint8_t>(value >> 8));
}

void put32(std::vector<uint8_t>& out, const uint32_t value) {
  for (unsigned shift = 0; shift < 32; shift += 8) out.push_back(static_cast<uint8_t>(value >> shift));
}

uint32_t crc32(const std::string& data) {
  uint32_t crc = 0xffffffffu;
  for (const unsigned char byte : data) {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

void putBe32(std::string& out, const uint32_t value) {
  out.push_back(static_cast<char>(value >> 24));
  out.push_back(static_cast<char>(value >> 16));
  out.push_back(static_cast<char>(value >> 8));
  out.push_back(static_cast<char>(value));
}

std::vector<File> validFiles() {
  std::string index;
  index += "apple";
  index.push_back('\0');
  putBe32(index, 0);
  putBe32(index, 3);
  index += "banana";
  index.push_back('\0');
  putBe32(index, 3);
  putBe32(index, 2);
  std::string synonyms = "apples";
  synonyms.push_back('\0');
  putBe32(synonyms, 0);
  return {{"sample.ifo", "StarDict's dict ifo file\nversion=2.4.2\nwordcount=2\nidxfilesize=29\n"},
          {"sample.idx", index},
          {"sample.dict", "abcde"},
          {"sample.syn", synonyms}};
}

std::vector<uint8_t> makeZip(const std::vector<File>& files, const uint16_t method = 0) {
  std::vector<uint8_t> out;
  struct Central {
    const File* file;
    uint32_t crc;
    uint32_t offset;
  };
  std::vector<Central> directory;
  for (const auto& file : files) {
    const uint32_t offset = static_cast<uint32_t>(out.size());
    const uint32_t crc = crc32(file.bytes);
    put32(out, 0x04034b50);
    put16(out, 20);
    put16(out, 0);
    put16(out, method);
    put16(out, 0);
    put16(out, 0);
    put32(out, crc);
    put32(out, static_cast<uint32_t>(file.bytes.size()));
    put32(out, static_cast<uint32_t>(file.bytes.size()));
    put16(out, static_cast<uint16_t>(file.name.size()));
    put16(out, 0);
    out.insert(out.end(), file.name.begin(), file.name.end());
    out.insert(out.end(), file.bytes.begin(), file.bytes.end());
    directory.push_back({&file, crc, offset});
  }
  const uint32_t directoryOffset = static_cast<uint32_t>(out.size());
  for (const Central& entry : directory) {
    const File& file = *entry.file;
    put32(out, 0x02014b50);
    put16(out, 20);
    put16(out, 20);
    put16(out, 0);
    put16(out, method);
    put16(out, 0);
    put16(out, 0);
    put32(out, entry.crc);
    put32(out, static_cast<uint32_t>(file.bytes.size()));
    put32(out, static_cast<uint32_t>(file.bytes.size()));
    put16(out, static_cast<uint16_t>(file.name.size()));
    put16(out, 0);
    put16(out, 0);
    put16(out, 0);
    put16(out, 0);
    put32(out, 0);
    put32(out, entry.offset);
    out.insert(out.end(), file.name.begin(), file.name.end());
  }
  const uint32_t directorySize = static_cast<uint32_t>(out.size()) - directoryOffset;
  put32(out, 0x06054b50);
  put16(out, 0);
  put16(out, 0);
  put16(out, static_cast<uint16_t>(files.size()));
  put16(out, static_cast<uint16_t>(files.size()));
  put32(out, directorySize);
  put32(out, directoryOffset);
  put16(out, 0);
  return out;
}

class MemoryArchive final : public StarDictZipPackage::ArchiveReader {
 public:
  explicit MemoryArchive(std::vector<uint8_t> bytes) : bytes_(std::move(bytes)) {}
  uint64_t size() const override { return bytes_.size(); }
  bool readAt(const uint64_t offset, void* output, const size_t bytes) override {
    if (!output || offset > bytes_.size() || bytes > bytes_.size() - static_cast<size_t>(offset)) return false;
    std::memcpy(output, bytes_.data() + offset, bytes);
    return true;
  }
  std::vector<uint8_t>& bytes() { return bytes_; }

 private:
  std::vector<uint8_t> bytes_;
};

class FakeInstallStore final : public InstallStore {
 public:
  bool exists = false;
  bool rejectBegin = false;
  bool rejectValidation = false;
  bool rejectPublish = false;
  bool rejectRollback = false;
  bool rejectOpenMember = false;
  bool began = false;
  bool published = false;
  bool rolledBack = false;
  std::string currentName;
  std::string currentFile;
  std::vector<std::pair<std::string, std::string>> staged;

  bool targetExists(const char*) override { return exists; }
  bool begin(const Plan&) override {
    began = true;
    return !rejectBegin;
  }
  bool openMember(const Member& member) override {
    if (rejectOpenMember) return false;
    currentName = member.name;
    currentFile.clear();
    return true;
  }
  bool write(const uint8_t* bytes, const size_t length) override {
    currentFile.append(reinterpret_cast<const char*>(bytes), length);
    return true;
  }
  bool finishMember(const Member& member) override {
    if (currentFile.size() != member.size) return false;
    staged.emplace_back(currentName, currentFile);
    return true;
  }
  bool validate(const Plan& plan) override { return !rejectValidation && staged.size() == plan.memberCount; }
  bool publish(const Plan&) override {
    published = !rejectPublish;
    return published;
  }
  bool rollback(const Plan&) override {
    rolledBack = true;
    staged.clear();
    return !rejectRollback;
  }
};

bool cancelAfterFirstChunk(void* context, const uint64_t completed, const uint64_t) {
  auto* callbackCount = static_cast<unsigned*>(context);
  ++*callbackCount;
  return completed == 0;
}

TEST(StarDictZipPackage, ImportsFlatStoredStarDictAndPublishesOnlyAfterValidation) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore store;
  EXPECT_EQ(StarDictZipPackage::install(archive, store, "english-basic"), Result::Installed);
  EXPECT_TRUE(store.began);
  EXPECT_TRUE(store.published);
  EXPECT_FALSE(store.rolledBack);
  ASSERT_EQ(store.staged.size(), 4u);
  EXPECT_EQ(store.staged[2].first, "sample.dict");
  EXPECT_EQ(store.staged[2].second, "abcde");
}

TEST(StarDictZipPackage, RejectsTraversalAndUnsupportedDeflateBeforeStorageChanges) {
  auto files = validFiles();
  files[1].name = "../sample.idx";
  MemoryArchive traversal(makeZip(files));
  FakeInstallStore traversalStore;
  EXPECT_EQ(StarDictZipPackage::install(traversal, traversalStore, "english-basic"), Result::InvalidArchive);
  EXPECT_FALSE(traversalStore.began);

  MemoryArchive deflate(makeZip(validFiles(), 8));
  FakeInstallStore deflateStore;
  EXPECT_EQ(StarDictZipPackage::install(deflate, deflateStore, "english-basic"), Result::InvalidArchive);
  EXPECT_FALSE(deflateStore.began);
}

TEST(StarDictZipPackage, RejectsMismatchedStemsDuplicatesAndUnexpectedFiles) {
  auto mismatched = validFiles();
  mismatched[1].name = "other.idx";
  MemoryArchive mismatch(makeZip(mismatched));
  FakeInstallStore mismatchStore;
  EXPECT_EQ(StarDictZipPackage::install(mismatch, mismatchStore, "english-basic"), Result::InvalidArchive);

  auto duplicate = validFiles();
  duplicate.push_back({"SAMPLE.IDX", duplicate[1].bytes});
  MemoryArchive duplicateZip(makeZip(duplicate));
  FakeInstallStore duplicateStore;
  EXPECT_EQ(StarDictZipPackage::install(duplicateZip, duplicateStore, "english-basic"), Result::InvalidArchive);

  auto unexpected = validFiles();
  unexpected.push_back({"sample.exe", "code"});
  MemoryArchive extra(makeZip(unexpected));
  FakeInstallStore extraStore;
  EXPECT_EQ(StarDictZipPackage::install(extra, extraStore, "english-basic"), Result::InvalidArchive);
}

TEST(StarDictZipPackage, CrcFailureRollsBackAndNeverPublishes) {
  MemoryArchive archive(makeZip(validFiles()));
  const auto found = std::search(archive.bytes().begin(), archive.bytes().end(), "abcde", "abcde" + 5);
  ASSERT_NE(found, archive.bytes().end());
  *found ^= 0x01;
  FakeInstallStore store;
  EXPECT_EQ(StarDictZipPackage::install(archive, store, "english-basic"), Result::InvalidArchive);
  EXPECT_TRUE(store.rolledBack);
  EXPECT_FALSE(store.published);
  EXPECT_TRUE(store.staged.empty());
}

TEST(StarDictZipPackage, CancellationRollsBackPrivateStageAndNeverPublishes) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore store;
  unsigned callbackCount = 0;
  EXPECT_EQ(StarDictZipPackage::install(archive, store, "english-basic", cancelAfterFirstChunk, &callbackCount),
            Result::Canceled);
  EXPECT_EQ(callbackCount, 2u);
  EXPECT_TRUE(store.rolledBack);
  EXPECT_FALSE(store.published);
  EXPECT_TRUE(store.staged.empty());
}

TEST(StarDictZipPackage, ExistingTargetAndInvalidIdsPreserveExistingData) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore existing;
  existing.exists = true;
  EXPECT_EQ(StarDictZipPackage::install(archive, existing, "english-basic"), Result::TargetExists);
  EXPECT_FALSE(existing.began);

  FakeInstallStore invalid;
  EXPECT_EQ(StarDictZipPackage::install(archive, invalid, "../escape"), Result::InvalidId);
  EXPECT_FALSE(invalid.began);

  const auto root = std::filesystem::temp_directory_path() / "nooir-stardict-visible-existing-test";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "dictionaries" / "english-basic");
  std::filesystem::create_directories(root / "packages");
  HalStorage::setTestRoot(root);
  const auto archiveBytes = makeZip(validFiles());
  {
    std::ofstream package(root / "packages" / "sample.zip", std::ios::binary);
    package.write(reinterpret_cast<const char*>(archiveBytes.data()),
                  static_cast<std::streamsize>(archiveBytes.size()));
  }
  HalStorage storage;
  EXPECT_EQ(StarDictZipPackage::installFromSd(storage, "/packages/sample.zip", "english-basic"), Result::TargetExists);
  EXPECT_TRUE(std::filesystem::exists(root / "dictionaries" / "english-basic"));
  std::filesystem::remove_all(root);
}

TEST(StarDictZipPackage, ValidationAndPublicationFailuresRollbackPrivateStage) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore invalidDictionary;
  invalidDictionary.rejectValidation = true;
  EXPECT_EQ(StarDictZipPackage::install(archive, invalidDictionary, "english-basic"), Result::InvalidDictionary);
  EXPECT_TRUE(invalidDictionary.rolledBack);
  EXPECT_FALSE(invalidDictionary.published);

  FakeInstallStore publishFailure;
  publishFailure.rejectPublish = true;
  EXPECT_EQ(StarDictZipPackage::install(archive, publishFailure, "english-basic"), Result::StorageError);
  EXPECT_TRUE(publishFailure.rolledBack);
  EXPECT_FALSE(publishFailure.published);
}

TEST(StarDictZipPackage, FailedStageCreationStillRequestsCleanup) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore store;
  store.rejectBegin = true;
  EXPECT_EQ(StarDictZipPackage::install(archive, store, "english-basic"), Result::StorageError);
  EXPECT_TRUE(store.began);
  EXPECT_TRUE(store.rolledBack);
}

TEST(StarDictZipPackage, CleanupFailureIsReportedAsStorageError) {
  MemoryArchive archive(makeZip(validFiles()));
  FakeInstallStore canceled;
  canceled.rejectRollback = true;
  unsigned callbackCount = 0;
  EXPECT_EQ(StarDictZipPackage::install(archive, canceled, "english-basic", cancelAfterFirstChunk, &callbackCount),
            Result::StorageError);
  EXPECT_TRUE(canceled.rolledBack);
  EXPECT_FALSE(canceled.published);

  FakeInstallStore failedOpen;
  failedOpen.rejectOpenMember = true;
  failedOpen.rejectRollback = true;
  EXPECT_EQ(StarDictZipPackage::install(archive, failedOpen, "english-basic"), Result::StorageError);
  EXPECT_TRUE(failedOpen.rolledBack);
  EXPECT_FALSE(failedOpen.published);
}

TEST(StarDictZipPackage, OfflineSdInstallValidatesAndAtomicallyPublishesRealFiles) {
  const auto root = std::filesystem::temp_directory_path() / "nooir-stardict-package-test";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "packages");
  HalStorage::setTestRoot(root);
  const auto archiveBytes = makeZip(validFiles());
  {
    std::ofstream archive(root / "packages" / "sample.zip", std::ios::binary);
    archive.write(reinterpret_cast<const char*>(archiveBytes.data()),
                  static_cast<std::streamsize>(archiveBytes.size()));
  }

  HalStorage storage;
  EXPECT_EQ(StarDictZipPackage::installFromSd(storage, "/packages/sample.zip", "english-basic"), Result::Installed);
  EXPECT_TRUE(std::filesystem::exists(root / ".dictionaries" / "english-basic" / "sample.idx"));
  EXPECT_TRUE(std::filesystem::exists(root / ".dictionaries" / "english-basic" / "sample.dict"));
  EXPECT_FALSE(std::filesystem::exists(root / ".dictionaries" / ".english-basic.installing"));
  EXPECT_EQ(StarDictZipPackage::installFromSd(storage, "/packages/sample.zip", "english-basic"), Result::TargetExists);
  std::filesystem::remove_all(root);
}

TEST(StarDictZipPackage, InvalidIndexDoesNotPublishAndCleansPrivateStage) {
  const auto root = std::filesystem::temp_directory_path() / "nooir-stardict-bad-index-test";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root / "packages");
  HalStorage::setTestRoot(root);
  auto files = validFiles();
  files[1].bytes[6] = static_cast<char>(0xff);  // Corrupt the first record's offset.
  const auto archiveBytes = makeZip(files);
  {
    std::ofstream archive(root / "packages" / "bad.zip", std::ios::binary);
    archive.write(reinterpret_cast<const char*>(archiveBytes.data()),
                  static_cast<std::streamsize>(archiveBytes.size()));
  }

  HalStorage storage;
  EXPECT_EQ(StarDictZipPackage::installFromSd(storage, "/packages/bad.zip", "bad-dict"), Result::InvalidDictionary);
  EXPECT_FALSE(std::filesystem::exists(root / ".dictionaries" / "bad-dict"));
  EXPECT_FALSE(std::filesystem::exists(root / ".dictionaries" / ".bad-dict.installing"));
  std::filesystem::remove_all(root);
}

}  // namespace
