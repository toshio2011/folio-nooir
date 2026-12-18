#pragma once

#if defined(SIMULATOR)
namespace VerifiedResourceInstall {
class ActivityContextProvider;
ActivityContextProvider* simulatorFixtureProvider(bool isX3);
}  // namespace VerifiedResourceInstall
#endif
