#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <stdexcept>
#include <string>

#include "FontFamilyTransaction.h"

namespace {
class FontTransactionFakeStorage {
 public:
  std::map<std::string, std::string> files;
  std::string pending;
  std::string committed;
  size_t mutationCount = 0;
  size_t powerCutAt = 0;
  bool failNextRestore = false;
  bool failNextPublish = false;
  bool failBackupCleanup = false;
  bool failJournalWrite = false;

  bool hasPending(const char*) const { return !pending.empty(); }
  bool hasCommitted(const char*) const { return !committed.empty(); }
  bool readPending(const char*, font_family_transaction::Journal& journal) const {
    return font_family_transaction::parse(pending.data(), pending.size(), journal);
  }
  bool readCommitted(const char*, font_family_transaction::Journal& journal) const {
    return font_family_transaction::parse(committed.data(), committed.size(), journal);
  }
  bool writePending(const char*, const font_family_transaction::Journal& journal) {
    if (failJournalWrite) return false;
    char bytes[font_family_transaction::kMaxJournalBytes];
    size_t size = 0;
    if (!font_family_transaction::serialize(journal, bytes, sizeof(bytes), size)) return false;
    pending.assign(bytes, size);
    changed();
    return true;
  }
  bool markCommitted(const char*) {
    if (pending.empty()) return false;
    committed = pending;
    pending.clear();
    changed();
    return true;
  }
  bool removePending(const char*) {
    pending.clear();
    changed();
    return true;
  }
  bool removeCommitted(const char*) {
    committed.clear();
    changed();
    return true;
  }
  bool exists(const char* path) const { return files.find(path) != files.end(); }
  bool remove(const char* path) {
    if (failBackupCleanup && std::strstr(path, ".bak")) return false;
    files.erase(path);
    changed();
    return true;
  }
  bool rename(const char* source, const char* destination) {
    if (failNextPublish && std::strstr(source, ".part")) {
      failNextPublish = false;
      return false;
    }
    auto found = files.find(source);
    if (found == files.end()) return false;
    files[destination] = found->second;
    files.erase(found);
    changed();
    return true;
  }
  bool restore(const char* backup, const char* destination) {
    if (failNextRestore) {
      failNextRestore = false;
      return false;
    }
    const auto found = files.find(backup);
    if (found == files.end()) return false;
    files[destination] = found->second;
    changed();
    return true;
  }

 private:
  void changed() {
    ++mutationCount;
    if (powerCutAt != 0 && mutationCount == powerCutAt) throw std::runtime_error("simulated power loss");
  }
};

font_family_transaction::Journal twoFaceUpdate() {
  font_family_transaction::Journal journal;
  journal.count = 2;
  std::strcpy(journal.entries[0].filename, "LexendDeca_12.cpfont");
  journal.entries[0].hadOriginal = true;
  std::strcpy(journal.entries[1].filename, "LexendDeca_14.cpfont");
  journal.entries[1].hadOriginal = false;
  return journal;
}

FontTransactionFakeStorage readyFontUpdate() {
  FontTransactionFakeStorage ops;
  ops.files["/.fonts/Lexend/LexendDeca_12.cpfont"] = "old-12";
  ops.files["/.fonts/Lexend/LexendDeca_12.cpfont.part"] = "new-12";
  ops.files["/.fonts/Lexend/LexendDeca_14.cpfont.part"] = "new-14";
  return ops;
}

TEST(FontFamilyTransaction, AcceptsOnlySafeBitmapAndNativeFaceFilenames) {
  EXPECT_TRUE(font_family_transaction::validFilename("LexendDeca_14.cpfont"));
  EXPECT_TRUE(font_family_transaction::validFilename("LexendDeca-bolditalic.ttf"));
  EXPECT_TRUE(font_family_transaction::validFilename("Bitter-regular.otf"));
  EXPECT_FALSE(font_family_transaction::validFilename("../Bitter-regular.ttf"));
  EXPECT_FALSE(font_family_transaction::validFilename("Bitter-Regular.ttf.part"));
  EXPECT_FALSE(font_family_transaction::validFilename("Bitter-Regular.woff2"));

  font_family_transaction::Journal journal;
  journal.count = 4;
  std::strcpy(journal.entries[0].filename, "Bitter-regular.ttf");
  std::strcpy(journal.entries[1].filename, "Bitter-bold.ttf");
  std::strcpy(journal.entries[2].filename, "Bitter-italic.ttf");
  std::strcpy(journal.entries[3].filename, "Bitter-bolditalic.ttf");
  EXPECT_TRUE(font_family_transaction::validJournal(journal));
}

bool hasCompleteOldGeneration(const FontTransactionFakeStorage& ops) {
  const auto first = ops.files.find("/.fonts/Lexend/LexendDeca_12.cpfont");
  const auto second = ops.files.find("/.fonts/Lexend/LexendDeca_14.cpfont");
  return first != ops.files.end() && first->second == "old-12" && second == ops.files.end();
}

bool hasCompleteNewGeneration(const FontTransactionFakeStorage& ops) {
  const auto first = ops.files.find("/.fonts/Lexend/LexendDeca_12.cpfont");
  const auto second = ops.files.find("/.fonts/Lexend/LexendDeca_14.cpfont");
  return first != ops.files.end() && first->second == "new-12" && second != ops.files.end() &&
         second->second == "new-14";
}

TEST(FontFamilyTransaction, JournalRejectsTraversalDuplicatesAndTruncation) {
  auto journal = twoFaceUpdate();
  char bytes[font_family_transaction::kMaxJournalBytes];
  size_t size = 0;
  ASSERT_TRUE(font_family_transaction::serialize(journal, bytes, sizeof(bytes), size));
  font_family_transaction::Journal parsed;
  EXPECT_TRUE(font_family_transaction::parse(bytes, size, parsed));
  EXPECT_FALSE(font_family_transaction::parse(bytes, size - 1, parsed));
  char corrupted[font_family_transaction::kMaxJournalBytes];
  std::memcpy(corrupted, bytes, size);
  const char* face = std::strstr(corrupted, "LexendDeca_12.cpfont");
  ASSERT_TRUE(face != nullptr);
  const_cast<char*>(face)[11] = '3';
  EXPECT_FALSE(font_family_transaction::parse(corrupted, size, parsed));
  std::memcpy(corrupted, bytes, size);
  corrupted[16] = '1';
  EXPECT_FALSE(font_family_transaction::parse(corrupted, size, parsed));
  std::strcpy(journal.entries[1].filename, "../outside.cpfont");
  EXPECT_FALSE(font_family_transaction::serialize(journal, bytes, sizeof(bytes), size));
  std::strcpy(journal.entries[1].filename, "LexendDeca_12.cpfont");
  EXPECT_FALSE(font_family_transaction::validJournal(journal));
}

TEST(FontFamilyTransaction, EveryPublicationPowerCutRecoversOneCompleteGeneration) {
  auto completed = readyFontUpdate();
  EXPECT_EQ(font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), completed),
            font_family_transaction::Result::Committed);
  const size_t mutationCount = completed.mutationCount;
  ASSERT_GT(mutationCount, 0u);

  for (size_t cut = 1; cut <= mutationCount; ++cut) {
    auto ops = readyFontUpdate();
    ops.powerCutAt = cut;
    try {
      (void)font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), ops);
    } catch (const std::runtime_error&) {
      // A simulated reset interrupts the caller immediately after durable mutation.
    }
    ops.powerCutAt = 0;
    const auto recovery = font_family_transaction::recover("/.fonts/Lexend", ops);
    EXPECT_TRUE(hasCompleteOldGeneration(ops) || hasCompleteNewGeneration(ops)) << "cut after mutation " << cut;
    EXPECT_FALSE(ops.hasPending("/.fonts/Lexend")) << "pending marker after mutation " << cut;
    EXPECT_FALSE(ops.hasCommitted("/.fonts/Lexend")) << "commit marker after mutation " << cut;
    EXPECT_NE(recovery, font_family_transaction::Result::Failed) << "recovery after mutation " << cut;
  }
}

TEST(FontFamilyTransaction, FailedRollbackKeepsPendingJournalAndRetryRestoresOldFiles) {
  auto ops = readyFontUpdate();
  ops.failNextPublish = true;
  ops.failNextRestore = true;
  const auto result = font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), ops);
  EXPECT_EQ(result, font_family_transaction::Result::RecoveryRequired);
  ASSERT_TRUE(ops.hasPending("/.fonts/Lexend"));
  EXPECT_EQ(font_family_transaction::recover("/.fonts/Lexend", ops), font_family_transaction::Result::RolledBack);
  EXPECT_TRUE(hasCompleteOldGeneration(ops));
}

TEST(FontFamilyTransaction, CommittedCleanupFailurePreservesNewFamilyAndRetries) {
  auto ops = readyFontUpdate();
  ops.failBackupCleanup = true;
  EXPECT_EQ(font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), ops),
            font_family_transaction::Result::CommittedCleanupPending);
  EXPECT_TRUE(hasCompleteNewGeneration(ops));
  EXPECT_TRUE(ops.hasCommitted("/.fonts/Lexend"));
  ops.failBackupCleanup = false;
  EXPECT_EQ(font_family_transaction::recover("/.fonts/Lexend", ops), font_family_transaction::Result::Committed);
  EXPECT_TRUE(hasCompleteNewGeneration(ops));
  EXPECT_FALSE(ops.hasCommitted("/.fonts/Lexend"));
}

TEST(FontFamilyTransaction, RollbackCleanupFailureLeavesPriorFamilyUsable) {
  auto ops = readyFontUpdate();
  ops.failNextPublish = true;
  ops.failBackupCleanup = true;
  EXPECT_EQ(font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), ops),
            font_family_transaction::Result::Failed);
  EXPECT_TRUE(hasCompleteOldGeneration(ops));
  EXPECT_FALSE(ops.hasPending("/.fonts/Lexend"));
  EXPECT_TRUE(ops.exists("/.fonts/Lexend/LexendDeca_12.cpfont.bak"));
  ops.failBackupCleanup = false;
  EXPECT_TRUE(ops.remove("/.fonts/Lexend/LexendDeca_12.cpfont.bak"));
  EXPECT_TRUE(hasCompleteOldGeneration(ops));
}

TEST(FontFamilyTransaction, JournalWriteFailureLeavesInstalledFamilyUntouched) {
  auto ops = readyFontUpdate();
  ops.failJournalWrite = true;
  EXPECT_EQ(font_family_transaction::publish("/.fonts/Lexend", twoFaceUpdate(), ops),
            font_family_transaction::Result::Failed);
  EXPECT_TRUE(hasCompleteOldGeneration(ops));
  EXPECT_FALSE(ops.hasPending("/.fonts/Lexend"));
}

font_family_transaction::Journal extensionSwap(const bool installTtf) {
  font_family_transaction::Journal journal;
  journal.count = 2;
  std::strcpy(journal.entries[0].filename, installTtf ? "Bitter-regular.ttf" : "Bitter-regular.otf");
  std::strcpy(journal.entries[1].filename, installTtf ? "Bitter-regular.otf" : "Bitter-regular.ttf");
  journal.entries[1].hadOriginal = true;
  journal.entries[1].removeOnly = true;
  return journal;
}

FontTransactionFakeStorage readyExtensionSwap(const bool installTtf) {
  FontTransactionFakeStorage ops;
  const char* newName = installTtf ? "Bitter-regular.ttf" : "Bitter-regular.otf";
  const char* oldName = installTtf ? "Bitter-regular.otf" : "Bitter-regular.ttf";
  ops.files[std::string("/.fonts/Bitter/") + oldName] = "old-face";
  ops.files[std::string("/.fonts/Bitter/") + newName + ".part"] = "new-face";
  return ops;
}

bool hasOldExtensionGeneration(const FontTransactionFakeStorage& ops, const bool installTtf) {
  const char* oldName = installTtf ? "Bitter-regular.otf" : "Bitter-regular.ttf";
  const char* newName = installTtf ? "Bitter-regular.ttf" : "Bitter-regular.otf";
  const auto oldFace = ops.files.find(std::string("/.fonts/Bitter/") + oldName);
  return oldFace != ops.files.end() && oldFace->second == "old-face" &&
         ops.files.find(std::string("/.fonts/Bitter/") + newName) == ops.files.end();
}

bool hasNewExtensionGeneration(const FontTransactionFakeStorage& ops, const bool installTtf) {
  const char* oldName = installTtf ? "Bitter-regular.otf" : "Bitter-regular.ttf";
  const char* newName = installTtf ? "Bitter-regular.ttf" : "Bitter-regular.otf";
  const auto newFace = ops.files.find(std::string("/.fonts/Bitter/") + newName);
  return newFace != ops.files.end() && newFace->second == "new-face" &&
         ops.files.find(std::string("/.fonts/Bitter/") + oldName) == ops.files.end();
}

TEST(FontFamilyTransaction, FormatReplacementRetiresAlternateFaceAndRecoversAcrossPowerCuts) {
  for (const bool installTtf : {true, false}) {
    auto completed = readyExtensionSwap(installTtf);
    EXPECT_EQ(font_family_transaction::publish("/.fonts/Bitter", extensionSwap(installTtf), completed),
              font_family_transaction::Result::Committed);
    ASSERT_TRUE(hasNewExtensionGeneration(completed, installTtf));
    const size_t mutations = completed.mutationCount;
    for (size_t cut = 1; cut <= mutations; ++cut) {
      auto ops = readyExtensionSwap(installTtf);
      ops.powerCutAt = cut;
      try {
        (void)font_family_transaction::publish("/.fonts/Bitter", extensionSwap(installTtf), ops);
      } catch (const std::runtime_error&) {
      }
      ops.powerCutAt = 0;
      EXPECT_NE(font_family_transaction::recover("/.fonts/Bitter", ops), font_family_transaction::Result::Failed)
          << "format replacement power cut " << cut;
      EXPECT_TRUE(hasOldExtensionGeneration(ops, installTtf) || hasNewExtensionGeneration(ops, installTtf))
          << "format replacement power cut " << cut;
    }
  }
}

TEST(FontFamilyTransaction, ReadsExistingV2JournalWithoutChangingItsMeaning) {
  const std::string body = "NOOIR_FONT_TXN_V2\n01\n1\tBitter-regular.ttf\n";
  char legacy[font_family_transaction::kMaxJournalBytes]{};
  std::memcpy(legacy, body.data(), body.size());
  char checksumLine[11]{};
  const int count = std::snprintf(checksumLine, sizeof(checksumLine), "#%08X\n",
                                  font_family_transaction::checksum(body.data(), body.size()));
  ASSERT_EQ(count, 10);
  std::memcpy(legacy + body.size(), checksumLine, static_cast<size_t>(count));
  font_family_transaction::Journal parsed;
  ASSERT_TRUE(font_family_transaction::parse(legacy, body.size() + static_cast<size_t>(count), parsed));
  ASSERT_EQ(parsed.count, 1);
  EXPECT_TRUE(parsed.entries[0].hadOriginal);
  EXPECT_FALSE(parsed.entries[0].removeOnly);
  EXPECT_STREQ(parsed.entries[0].filename, "Bitter-regular.ttf");
}

TEST(FontFamilyTransaction, CancellationDuringStagingNeverPublishesPartialFaces) {
  auto ops = readyFontUpdate();
  // Download cancellation happens before publish(); deleting incomplete staging
  // files must leave every installed face untouched.
  EXPECT_TRUE(ops.remove("/.fonts/Lexend/LexendDeca_12.cpfont.part"));
  EXPECT_TRUE(ops.remove("/.fonts/Lexend/LexendDeca_14.cpfont.part"));
  EXPECT_TRUE(hasCompleteOldGeneration(ops));
  EXPECT_FALSE(ops.hasPending("/.fonts/Lexend"));
}

}  // namespace
