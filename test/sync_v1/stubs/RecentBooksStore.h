#pragma once
#include <string>

struct RecentBook {
  std::string path;
  unsigned progressPercent;
};
struct TestRecentBooks {
  unsigned percent = 37;
  RecentBook getDataFromBook(const std::string& path) const { return {path, percent}; }
};
inline TestRecentBooks RECENT_BOOKS;
