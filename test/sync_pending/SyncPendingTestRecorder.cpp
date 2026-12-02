#include "sync/SyncPending.h"

#include <mutex>

#include "SyncPendingTestRecorder.h"

namespace {
std::mutex recorderMutex;
std::vector<SyncPendingTestRecorder::Mark> recordedMarks;
}  // namespace

namespace SyncPendingTestRecorder {
void reset() {
  std::lock_guard<std::mutex> lock(recorderMutex);
  recordedMarks.clear();
}

std::vector<Mark> marks() {
  std::lock_guard<std::mutex> lock(recorderMutex);
  return recordedMarks;
}
}  // namespace SyncPendingTestRecorder

namespace SyncPending {
bool mark(const std::string& path, const uint8_t bits) {
  std::lock_guard<std::mutex> lock(recorderMutex);
  recordedMarks.push_back({path, bits});
  return true;
}
}  // namespace SyncPending
