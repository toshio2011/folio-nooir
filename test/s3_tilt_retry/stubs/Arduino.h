#pragma once
#include <math.h>

#include <cstdint>
extern unsigned long s3TiltRetryMillis;
inline unsigned long millis() { return s3TiltRetryMillis; }
