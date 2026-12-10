#pragma once

#include <array>
#include <cstddef>

// Bounded one-shot handoff for touch releases that arrive around a slow UI
// update. The S3 input manager exposes completed taps as a per-update edge;
// keeping the edge here prevents the next poll from erasing it before the
// Reader activity consumes it.
class TouchTapLatch {
 public:
  struct Point {
    float x = 0.0f;
    float y = 0.0f;
  };

  static constexpr std::size_t kCapacity = 4;

  void push(const float x, const float y) {
    if (size_ == kCapacity) {
      head_ = (head_ + 1) % kCapacity;
      --size_;  // discard the oldest stale tap if the bounded queue fills
    }
    const std::size_t tail = (head_ + size_) % kCapacity;
    points_[tail] = {x, y};
    ++size_;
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
};
