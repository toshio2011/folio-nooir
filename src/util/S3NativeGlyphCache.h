#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "../../lib/EpdFont/EpdFontData.h"

// Small fixed-slot LRU for already-packed 2-bit native glyphs. The owner
// supplies one bounded PSRAM arena; metadata stays with the font-family owner
// in internal memory. A miss remains renderable even when a glyph is larger
// than one cache slot.
class S3NativeGlyphCache {
 public:
  static constexpr size_t kEntryCount = 64;
  static constexpr size_t kBytesPerEntry = 1024;
  static constexpr size_t kArenaBytes = kEntryCount * kBytesPerEntry;

  struct Stats {
    uint32_t hits = 0;
    uint32_t misses = 0;
    uint32_t inserts = 0;
    uint32_t evictions = 0;
    size_t occupied = 0;
  };

  void reset(uint8_t* arena = nullptr, const size_t arenaBytes = 0) {
    arena_ = arena;
    const size_t slots = arenaBytes / kBytesPerEntry;
    slotCount_ = slots < entries_.size() ? slots : entries_.size();
    sequence_ = 0;
    stats_ = {};
    for (auto& entry : entries_) entry = {};
  }

  bool enabled() const { return arena_ != nullptr && slotCount_ != 0; }
  size_t capacity() const { return slotCount_; }

  bool lookup(const uint32_t codepoint, const uint8_t style, EpdGlyph& glyph, const uint8_t*& bitmap,
              size_t& packedBytes) {
    bitmap = nullptr;
    packedBytes = 0;
    if (!enabled()) return false;
    for (size_t i = 0; i < slotCount_; ++i) {
      auto& entry = entries_[i];
      if (!entry.valid || entry.codepoint != codepoint || entry.style != style) continue;
      entry.lastUse = ++sequence_;
      glyph = entry.glyph;
      bitmap = arena_ + i * kBytesPerEntry;
      packedBytes = entry.packedBytes;
      ++stats_.hits;
      return true;
    }
    ++stats_.misses;
    return false;
  }

  bool insert(const uint32_t codepoint, const uint8_t style, const EpdGlyph& glyph, const uint8_t* packedBitmap,
              const size_t packedBytes) {
    if (!enabled() || packedBytes > kBytesPerEntry || (packedBytes != 0 && packedBitmap == nullptr)) return false;

    size_t target = slotCount_;
    for (size_t i = 0; i < slotCount_; ++i) {
      if (entries_[i].valid && entries_[i].codepoint == codepoint && entries_[i].style == style) {
        target = i;
        break;
      }
      if (!entries_[i].valid && target == slotCount_) target = i;
    }

    if (target == slotCount_) {
      target = 0;
      for (size_t i = 1; i < slotCount_; ++i) {
        if (entries_[i].lastUse < entries_[target].lastUse) target = i;
      }
      ++stats_.evictions;
    } else if (!entries_[target].valid) {
      ++stats_.occupied;
    }

    auto& entry = entries_[target];
    entry.codepoint = codepoint;
    entry.style = style;
    entry.glyph = glyph;
    entry.glyph.dataLength = static_cast<uint16_t>(packedBytes);
    entry.glyph.dataOffset = 0;
    entry.packedBytes = static_cast<uint16_t>(packedBytes);
    entry.lastUse = ++sequence_;
    entry.valid = true;
    if (packedBytes != 0) std::memcpy(arena_ + target * kBytesPerEntry, packedBitmap, packedBytes);
    ++stats_.inserts;
    return true;
  }

  Stats stats() const { return stats_; }

 private:
  struct Entry {
    uint32_t codepoint = 0;
    uint8_t style = 0;
    bool valid = false;
    uint16_t packedBytes = 0;
    uint64_t lastUse = 0;
    EpdGlyph glyph{};
  };

  std::array<Entry, kEntryCount> entries_{};
  uint8_t* arena_ = nullptr;
  size_t slotCount_ = 0;
  uint64_t sequence_ = 0;
  Stats stats_{};
};
