#pragma once

#include <cstddef>

namespace freeink_memory {

// Install the S3-reserve-aware allocator before the first FreeInk FtFont is used.
// Returns false if the FreeInk font library has already initialized or rejects the callbacks.
bool configureS3Allocator();
bool reserveAwareAllocatorInstalled();
void* allocateGlyphWorkspace(size_t bytes);
void releaseGlyphWorkspace(void* workspace);
void* allocateGlyphBitmapCache(size_t bytes);
void releaseGlyphBitmapCache(void* cache);

}  // namespace freeink_memory
