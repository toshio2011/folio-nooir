#include <HalStorage.h>

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include "util/BookmarkUtil.h"
#include "util/ClipFile.h"
#include "SyncPendingTestRecorder.h"
#include "sync/SyncPending.h"

namespace {
bool require(const bool condition, const char* message) {
  if (condition) return true;
  std::cerr << "FAIL: " << message << '\n';
  return false;
}

std::string pathFor(const std::string& book) {
  const std::string bookmarkPath = BookmarkUtil::getBookmarkPath(book);
  return "/.crosspoint/clippings/" + bookmarkPath.substr(BookmarkUtil::getBookmarksDir().size());
}
}  // namespace

int main() {
  Storage.reset();
  SyncPendingTestRecorder::reset();
  if (!require(ClipFile::savePageAnnotation("/Books/a.txt", 4, 0, 0.42f, "A page note"), "save text-page note"))
    return 1;
  const auto marks = SyncPendingTestRecorder::marks();
  if (!require(marks.size() == 1 && marks[0].path == "/Books/a.txt" &&
                   marks[0].bits == SyncPending::CLIPPINGS_BIT,
               "durable annotation enters clipping sync queue"))
    return 1;

  std::vector<ClippingEntry> entries;
  std::vector<std::string> notes;
  if (!require(ClipFile::load("/Books/a.txt", entries, notes), "load text-page note") ||
      !require(entries.size() == 1 && entries[0].isPageAnnotation && entries[0].text.empty(),
               "page note remains a text-empty annotation record") ||
      !require(entries[0].page == 4 && std::fabs(entries[0].percentage - 0.42f) < 0.001f,
               "page location and progress round trip") ||
      !require(notes.size() == 1 && notes[0] == "A page note", "annotation text round trips"))
    return 1;

  size_t count = 0;
  if (!require(ClipFile::count("/Books/a.txt", count) && count == 1, "annotation is counted") ||
      !require(!Storage.exists("/My Clippings.txt"), "page-only note is not exported as a highlight") ||
      !require(std::string(Storage.readFile(pathFor("/Books/a.txt")).c_str()).find("\"annotation\":true") !=
                   std::string::npos,
               "existing clipping JSON marks page notes"))
    return 1;

  if (!require(ClipFile::savePageAnnotation("/Books/b.cbz", 8, 0, 0.5f, "First note"), "save initial CBZ note") ||
      !require(ClipFile::savePageAnnotation("/Books/b.cbz", 8, 0, 0.6f, "Revised note"), "update CBZ note"))
    return 1;
  entries.clear();
  notes.clear();
  const bool loadedUpdatedCbz = ClipFile::load("/Books/b.cbz", entries, notes);
  if (!require(loadedUpdatedCbz, "reload updated CBZ annotation") ||
      !require(entries.size() == 1, "editing does not duplicate the annotation") ||
      !require(notes.size() == 1 && notes[0] == "Revised note", "editing updates annotation text") ||
      !require(std::fabs(entries[0].percentage - 0.6f) < 0.001f, "editing updates annotation progress"))
    return 1;

  ClippingEntry highlight;
  highlight.text = "A selected passage";
  highlight.page = 2;
  if (!require(ClipFile::append("/Books/c.epub", "A", highlight), "save EPUB highlight") ||
      !require(ClipFile::savePageAnnotation("/Books/c.epub", 2, 0, 0.2f, "A note about this page"),
               "save page annotation alongside highlight"))
    return 1;
  entries.clear();
  notes.clear();
  if (!require(ClipFile::load("/Books/c.epub", entries, notes) && entries.size() == 2 &&
                   !entries[0].isPageAnnotation && entries[0].text == "A selected passage" &&
                   entries[1].isPageAnnotation && notes[1] == "A note about this page",
               "annotation preserves existing highlight and note alignment") ||
      !require(ClipFile::replace("/Books/c.epub", entries, notes), "replace mixed annotation list"))
    return 1;
  entries.clear();
  notes.clear();
  if (!require(ClipFile::load("/Books/c.epub", entries, notes) && entries.size() == 2 &&
                   entries[0].text == "A selected passage" && entries[1].isPageAnnotation,
               "mixed records survive edit-list save"))
    return 1;

  std::cout << "ClipFile annotation smoke: 10 checks passed\n";
  return 0;
}
