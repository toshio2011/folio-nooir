#include "S3BuiltinFontSource.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <algorithm>
#include <cstring>
#include <new>

#include "S3BuiltinFontData.generated.h"

namespace {
class FlashFontSource final : public S3NativeFontSource {
 public:
  FlashFontSource(const uint8_t* bytes, const size_t size, const uint32_t identity)
      : bytes_(bytes), size_(size), identity_(identity) {}

  uint64_t size() const override { return size_; }
  uint32_t stableIdentity() const override { return identity_; }

  unsigned long readAt(const unsigned long offset, unsigned char* output, const unsigned long count) override {
    if (!output || offset >= size_) return 0;
    const size_t available = size_ - static_cast<size_t>(offset);
    const size_t bytesToRead = std::min(static_cast<size_t>(count), available);
    std::memcpy(output, bytes_ + offset, bytesToRead);
    return static_cast<unsigned long>(bytesToRead);
  }

 private:
  const uint8_t* bytes_;
  size_t size_;
  uint32_t identity_;
};
}  // namespace

bool s3BuiltinTypefaceFromStableId(const char* stableFamilyId, S3BuiltinTypeface& typeface) {
  if (!stableFamilyId) return false;
  if (std::strcmp(stableFamilyId, "lexend-deca") == 0) {
    typeface = S3BuiltinTypeface::LexendDeca;
    return true;
  }
  if (std::strcmp(stableFamilyId, "bitter") == 0) {
    typeface = S3BuiltinTypeface::Bitter;
    return true;
  }
  return false;
}

std::unique_ptr<S3NativeFontSource> openS3BuiltinTypeface(const S3BuiltinTypeface typeface) {
  switch (typeface) {
    case S3BuiltinTypeface::LexendDeca:
      return std::unique_ptr<S3NativeFontSource>(
          new (std::nothrow) FlashFontSource(s3_builtin_font_data::kLexendDeca, s3_builtin_font_data::kLexendDecaSize,
                                             s3_builtin_font_data::kLexendDecaIdentity));
    case S3BuiltinTypeface::Bitter:
      return std::unique_ptr<S3NativeFontSource>(new (std::nothrow) FlashFontSource(
          s3_builtin_font_data::kBitter, s3_builtin_font_data::kBitterSize, s3_builtin_font_data::kBitterIdentity));
  }
  return nullptr;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
