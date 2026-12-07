#include "PluginHubLocalCatalogProvider.h"

#include <stdio.h>
#include <string.h>

namespace PluginHubOffline {
namespace {
constexpr size_t kPackageIdMaxLength = kIdCapacity - 1;
}

LocalCatalogProvider::LocalCatalogProvider()
    : catalog_(),
      reader_("local-catalog"),
      root_(),
      manifest_(),
      state_(State::Idle),
      candidateName_{},
      packageId_{},
      manifestPath_{},
      readBuffer_{},
      rootEntries_(0),
      packageDirectories_(0),
      manifestRemaining_(0) {}

bool LocalCatalogProvider::begin() {
  catalog_.clear();
  rootEntries_ = 0;
  packageDirectories_ = 0;
  manifestRemaining_ = 0;
  state_ = State::Idle;
  closeManifest();
  root_ = Storage.open(kRootPath, O_RDONLY);
  if (!root_.isOpen() || !root_.isDirectory()) {
    root_.close();
    state_ = State::Unavailable;
    return false;
  }
  state_ = State::Scanning;
  return true;
}

void LocalCatalogProvider::closeManifest() {
  if (manifest_.isOpen()) manifest_.close();
  manifestRemaining_ = 0;
}

bool LocalCatalogProvider::openNextManifest() {
  HalFile entry = root_.openNextFile();
  if (!entry.isOpen()) {
    root_.close();
    state_ = State::Complete;
    return true;
  }
  ++rootEntries_;
  if (!entry.isDirectory()) {
    entry.close();
    return false;
  }
  if (packageDirectories_ >= kMaxPackageDirectories) {
    entry.close();
    root_.close();
    state_ = State::LimitReached;
    return true;
  }
  ++packageDirectories_;

  memset(candidateName_, 0, sizeof(candidateName_));
  entry.getName(candidateName_, sizeof(candidateName_));
  entry.close();
  candidateName_[sizeof(candidateName_) - 1] = '\0';

  // HAL implementations may return either a basename or a full path.
  const char* folder = candidateName_;
  for (const char* cursor = candidateName_; *cursor != '\0'; ++cursor) {
    if (*cursor == '/') folder = cursor + 1;
  }
  size_t folderLength = strlen(folder);
  while (folderLength > 0 && folder[folderLength - 1] == '/') --folderLength;
  if (folderLength == 0 || folderLength > kPackageIdMaxLength) return false;
  memcpy(packageId_, folder, folderLength);
  packageId_[folderLength] = '\0';
  if (!reader_.reset(packageId_)) return false;

  const int pathLength = snprintf(manifestPath_, sizeof(manifestPath_), "%s/%s/manifest.json", kRootPath, packageId_);
  if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(manifestPath_)) return false;
  manifest_ = Storage.open(manifestPath_, O_RDONLY);
  if (!manifest_.isOpen() || manifest_.isDirectory()) {
    closeManifest();
    return false;
  }
  const size_t size = manifest_.size();
  if (size == 0 || size > ManifestReader::kMaxManifestBytes) {
    closeManifest();
    return false;
  }
  manifestRemaining_ = size;
  return false;
}

bool LocalCatalogProvider::step() {
  if (state_ != State::Scanning) return false;

  if (manifest_.isOpen()) {
    const size_t requested = manifestRemaining_ < sizeof(readBuffer_) ? manifestRemaining_ : sizeof(readBuffer_);
    const int bytesRead = manifest_.read(readBuffer_, requested);
    if (bytesRead <= 0 || static_cast<size_t>(bytesRead) > requested ||
        reader_.feed(readBuffer_, static_cast<size_t>(bytesRead)) != ManifestReader::Status::Ready) {
      closeManifest();
      return false;
    }
    manifestRemaining_ -= static_cast<size_t>(bytesRead);
    if (manifestRemaining_ != 0) return false;

    const Result result = reader_.finish(catalog_);
    closeManifest();
    if (result == Result::Ok && catalog_.size() == kMaxEntries) {
      root_.close();
      state_ = State::LimitReached;
      return true;
    }
    return result == Result::Ok;
  }

  if (rootEntries_ >= kMaxRootEntries || catalog_.size() >= kMaxEntries) {
    root_.close();
    state_ = State::LimitReached;
    return true;
  }
  return openNextManifest();
}

}  // namespace PluginHubOffline
