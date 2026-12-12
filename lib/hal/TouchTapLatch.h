#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Bounded handoff for Pro touch releases sampled by synchronous nested polls.
// InputManager exposes a tap as a non-consuming, per-update edge; the caller
// supplies that poll's generation so a pre-update check and the post-update
// capture cannot enqueue the same edge twice.
class TouchTapLatch {
 public:
  struct Point {
    float x = 0.0f;
    float y = 0.0f;
  };

  static constexpr std::size_t kCapacity = 4;

  bool capture(const std::uint32_t inputGeneration, const float x, const float y) {
    if (hasCapturedGeneration_ && inputGeneration == lastCapturedGeneration_) return false;
    lastCapturedGeneration_ = inputGeneration;
    hasCapturedGeneration_ = true;

    if (size_ == kCapacity) {
      head_ = (head_ + 1) % kCapacity;
      --size_;  // Discard the oldest stale tap if the bounded queue fills.
    }
    const std::size_t tail = (head_ + size_) % kCapacity;
    points_[tail] = {x, y};
    ++size_;
    return true;
  }

  bool pop(Point& point) {
    if (size_ == 0) return false;
    point = points_[head_];
    head_ = (head_ + 1) % kCapacity;
    --size_;
    return true;
  }

  std::size_t size() const { return size_; }

 private:
  std::array<Point, kCapacity> points_{};
  std::size_t head_ = 0;
  std::size_t size_ = 0;
  std::uint32_t lastCapturedGeneration_ = 0;
  bool hasCapturedGeneration_ = false;
};
