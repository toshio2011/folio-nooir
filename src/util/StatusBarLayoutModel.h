#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace status_bar_layout_model {

// Six shared positions: top and bottom, each with left, center, and right.
// A position stores its ordered fields in a compact value suitable for the
// settings JSON file. The model has no renderer or device dependencies.
enum class Slot : uint8_t { TopLeft = 0, TopCenter, TopRight, BottomLeft, BottomCenter, BottomRight };
enum class Field : uint8_t { PageCount = 1, ProgressPercent, Title, Battery, Clock };

inline constexpr size_t kSlotCount = 6;
inline constexpr size_t kMaxFieldsPerSlot = 5;
inline constexpr uint8_t kFieldCount = 5;

struct FieldList {
  std::array<Field, kMaxFieldsPerSlot> fields{};
  uint8_t count = 0;
};

struct Layout {
  std::array<uint32_t, kSlotCount> encodedSlots{};
};

struct EdgeFieldSet {
  bool pageCount = false;
  bool progressPercent = false;
  bool title = false;
  bool battery = false;
  bool clock = false;

  constexpr bool any() const { return pageCount || progressPercent || title || battery || clock; }
};

constexpr bool validSlot(const Slot slot) { return static_cast<uint8_t>(slot) < kSlotCount; }

constexpr bool validField(const Field field) {
  const auto raw = static_cast<uint8_t>(field);
  return raw >= static_cast<uint8_t>(Field::PageCount) && raw <= static_cast<uint8_t>(Field::Clock);
}

constexpr FieldList decodeSlot(const uint32_t encoded) {
  FieldList decoded{};
  const uint8_t count = static_cast<uint8_t>(encoded & 0x7u);
  if (count > kMaxFieldsPerSlot) return decoded;

  for (uint8_t index = 0; index < count; ++index) {
    const uint8_t rawField = static_cast<uint8_t>((encoded >> (3u + index * 3u)) & 0x7u);
    const Field field = static_cast<Field>(rawField);
    if (!validField(field)) return {};
    for (uint8_t prior = 0; prior < index; ++prior) {
      if (decoded.fields[prior] == field) return {};
    }
    decoded.fields[index] = field;
  }
  decoded.count = count;
  return decoded;
}

constexpr uint32_t encodeSlot(const FieldList& list) {
  const uint8_t count = list.count > kMaxFieldsPerSlot ? static_cast<uint8_t>(kMaxFieldsPerSlot) : list.count;
  uint32_t encoded = count;
  for (uint8_t index = 0; index < count; ++index) {
    if (!validField(list.fields[index])) return 0;
    for (uint8_t prior = 0; prior < index; ++prior) {
      if (list.fields[prior] == list.fields[index]) return 0;
    }
    encoded |= static_cast<uint32_t>(list.fields[index]) << (3u + index * 3u);
  }
  return encoded;
}

constexpr FieldList fieldsFor(const Layout& layout, const Slot slot) {
  return validSlot(slot) ? decodeSlot(layout.encodedSlots[static_cast<size_t>(slot)]) : FieldList{};
}

constexpr bool contains(const Layout& layout, const Slot slot, const Field field) {
  if (!validField(field)) return false;
  const FieldList list = fieldsFor(layout, slot);
  for (uint8_t index = 0; index < list.count; ++index) {
    if (list.fields[index] == field) return true;
  }
  return false;
}

inline bool toggleField(Layout& layout, const Slot slot, const Field field) {
  if (!validSlot(slot) || !validField(field)) return false;
  FieldList list = fieldsFor(layout, slot);
  for (uint8_t index = 0; index < list.count; ++index) {
    if (list.fields[index] != field) continue;
    for (uint8_t move = index; move + 1 < list.count; ++move) list.fields[move] = list.fields[move + 1];
    list.fields[--list.count] = {};
    layout.encodedSlots[static_cast<size_t>(slot)] = encodeSlot(list);
    return true;
  }
  if (list.count >= kMaxFieldsPerSlot) return false;
  list.fields[list.count++] = field;
  layout.encodedSlots[static_cast<size_t>(slot)] = encodeSlot(list);
  return true;
}

inline bool assignFieldOrder(Layout& layout, const Slot slot, const Field field, const uint8_t oneBasedOrder) {
  if (!validSlot(slot) || !validField(field) || oneBasedOrder > kMaxFieldsPerSlot) return false;
  FieldList list = fieldsFor(layout, slot);
  uint8_t existing = list.count;
  for (uint8_t index = 0; index < list.count; ++index) {
    if (list.fields[index] == field) {
      existing = index;
      break;
    }
  }
  if (existing < list.count) {
    for (uint8_t index = existing; index + 1 < list.count; ++index) list.fields[index] = list.fields[index + 1];
    list.fields[--list.count] = {};
  }
  if (oneBasedOrder == 0) {
    layout.encodedSlots[static_cast<size_t>(slot)] = encodeSlot(list);
    return true;
  }
  if (list.count >= kMaxFieldsPerSlot) return false;
  const uint8_t insertion = oneBasedOrder - 1 < list.count ? oneBasedOrder - 1 : list.count;
  for (uint8_t index = list.count; index > insertion; --index) list.fields[index] = list.fields[index - 1];
  list.fields[insertion] = field;
  ++list.count;
  layout.encodedSlots[static_cast<size_t>(slot)] = encodeSlot(list);
  return true;
}

constexpr uint8_t fieldOrder(const Layout& layout, const Slot slot, const Field field) {
  const FieldList list = fieldsFor(layout, slot);
  for (uint8_t index = 0; index < list.count; ++index) {
    if (list.fields[index] == field) return index + 1;
  }
  return 0;
}

inline bool moveField(Layout& layout, const Slot slot, const uint8_t from, const uint8_t to) {
  if (!validSlot(slot)) return false;
  FieldList list = fieldsFor(layout, slot);
  if (from >= list.count || to >= list.count || from == to) return false;
  const Field moved = list.fields[from];
  if (from < to) {
    for (uint8_t index = from; index < to; ++index) list.fields[index] = list.fields[index + 1];
  } else {
    for (uint8_t index = from; index > to; --index) list.fields[index] = list.fields[index - 1];
  }
  list.fields[to] = moved;
  layout.encodedSlots[static_cast<size_t>(slot)] = encodeSlot(list);
  return true;
}

constexpr bool edgeHasFields(const Layout& layout, const bool topPosition) {
  const size_t first = topPosition ? 0 : 3;
  return decodeSlot(layout.encodedSlots[first]).count != 0 || decodeSlot(layout.encodedSlots[first + 1]).count != 0 ||
         decodeSlot(layout.encodedSlots[first + 2]).count != 0;
}

constexpr EdgeFieldSet assignedFieldsForEdge(const Layout& layout, const bool topPosition) {
  EdgeFieldSet assigned{};
  const size_t first = topPosition ? 0 : 3;
  for (size_t column = 0; column < 3; ++column) {
    const FieldList list = decodeSlot(layout.encodedSlots[first + column]);
    for (uint8_t index = 0; index < list.count; ++index) {
      switch (list.fields[index]) {
        case Field::PageCount: assigned.pageCount = true; break;
        case Field::ProgressPercent: assigned.progressPercent = true; break;
        case Field::Title: assigned.title = true; break;
        case Field::Battery: assigned.battery = true; break;
        case Field::Clock: assigned.clock = true; break;
      }
    }
  }
  return assigned;
}

constexpr size_t slotIndex(const Slot slot) { return static_cast<size_t>(slot); }
constexpr bool slotIsTop(const Slot slot) { return validSlot(slot) && slotIndex(slot) < 3; }
constexpr uint8_t slotColumn(const Slot slot) { return validSlot(slot) ? static_cast<uint8_t>(slotIndex(slot) % 3) : 0; }

}  // namespace status_bar_layout_model
