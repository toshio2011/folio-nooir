#pragma once

#include <cstddef>
#include <string>

// Personal reviews are kept outside the per-library summary table so a large
// library does not retain one std::string object per book.
class BookReviewStore {
 public:
  static constexpr size_t MAX_REVIEW_BYTES = 512;

  static bool load(const std::string& bookPath, std::string& review);
  static bool save(const std::string& bookPath, const std::string& review);
  static bool remove(const std::string& bookPath);
  static bool move(const std::string& oldBookPath, const std::string& newBookPath);
};
