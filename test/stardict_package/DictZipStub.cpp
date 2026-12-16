#include "DictZip.h"

namespace DictZip {
bool parse(HalFile&, Info* info) {
  if (info) *info = {};
  return false;
}
bool extractEntry(const char*, uint32_t, uint32_t, HalFile&) { return false; }
}  // namespace DictZip
