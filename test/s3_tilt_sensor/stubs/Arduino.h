#pragma once

#include <cstdint>
#include <math.h>

extern unsigned long s3TiltTestMillis;
inline unsigned long millis() { return s3TiltTestMillis; }
