#pragma once

// The official 1.6.7 application includes SdFat.h from its shared startup
// translation unit, but the native simulator replaces the physical SD HAL and
// does not compile SdFat-backed storage. Keep this include-only shim confined
// to native validation builds; any firmware use must resolve the pinned SDK's
// real SdFat dependency instead.
#if !defined(SIMULATOR)
#error "simulator_compat/SdFat.h must never be used by firmware builds"
#endif
