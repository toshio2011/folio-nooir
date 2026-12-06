#pragma once
#include <cstdint>
#include <math.h>
extern unsigned long s3TiltRetryMillis;
inline unsigned long millis() { return s3TiltRetryMillis; }
