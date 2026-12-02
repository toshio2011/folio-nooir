#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace SyncPendingTestRecorder {
struct Mark {
  std::string path;
  uint8_t bits;
};

void reset();
std::vector<Mark> marks();
}  // namespace SyncPendingTestRecorder
