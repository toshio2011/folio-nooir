#pragma once

#include <cstdint>
#include <cmath>

extern unsigned long g_tiltSensorTestMillis;
inline unsigned long millis() { return g_tiltSensorTestMillis; }
