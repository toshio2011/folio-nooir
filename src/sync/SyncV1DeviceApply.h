#pragma once

#include "SyncV1Snapshot.h"
#include "network/SyncV1Https.h"

namespace SyncV1DeviceApply {
SyncV1Snapshot::Result pullOne(const SyncV1Https::Session& session, const bool* cancel = nullptr);
}  // namespace SyncV1DeviceApply
