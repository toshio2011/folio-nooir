#include "EmbeddedReaderFallbackFont.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>

#include "NooirLexendFallback.generated.h"
#include "S3NativeFontFamily.h"

namespace {
class EmbeddedLexendSource final : public S3NativeFontSource {
 public:
  uint64_t size() const override { return nooirLexendFallbackSize; }
  uint32_t stableIdentity() const override { return nooirLexendFallbackIdentity; }
  unsigned long readAt(const unsigned long offset, unsigned char* buffer, const unsigned long count) override {
    if (!buffer || offset >= nooirLexendFallbackSize || offset > std::numeric_limits<size_t>::max()) return 0;
    const size_t available = nooirLexendFallbackSize - static_cast<size_t>(offset);
    const size_t copySize = std::min(available, static_cast<size_t>(count));
    std::memcpy(buffer, nooirLexendFallbackBytes + static_cast<size_t>(offset), copySize);
    return static_cast<unsigned long>(copySize);
  }
};
}  // namespace

std::unique_ptr<S3NativeFontSource> makeEmbeddedReaderFallbackFont() {
  return std::unique_ptr<S3NativeFontSource>(new (std::nothrow) EmbeddedLexendSource());
}

#endif
