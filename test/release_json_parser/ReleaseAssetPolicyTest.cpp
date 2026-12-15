#include <gtest/gtest.h>

#include <cstring>

#include "ReleaseAssetPolicy.h"

TEST(ReleaseAssetPolicy, UsesApprovedFixedFirmwareNamesForAllTargets) {
  struct Case {
    release_asset_policy::Target target;
    const char* expected;
  };
  const Case cases[] = {
      {release_asset_policy::Target::X3, "firmware.bin"},
      {release_asset_policy::Target::OriginalX4, "firmware.bin"},
      {release_asset_policy::Target::X4Pro, "firmware-x4pro.bin"},
      {release_asset_policy::Target::X4Classic, "firmware-x4c.bin"},
      {release_asset_policy::Target::Picco, "firmware-picco.bin"},
  };
  for (const auto& item : cases) {
    char output[80];
    ASSERT_TRUE(release_asset_policy::expectedAssetName(item.target, "v1.6.8", output, sizeof(output)));
    EXPECT_STREQ(output, item.expected);
  }
}

TEST(ReleaseAssetPolicy, MapsOnlyCanonicalDeviceProfilesAndRejectsUnknownNames) {
  using release_asset_policy::Target;
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x3"), Target::X3);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x3_uc8279"), Target::X3);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x4"), Target::OriginalX4);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x4_pro"), Target::X4Pro);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x4_classic"), Target::X4Classic);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("picco"), Target::Picco);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile(nullptr), Target::Unknown);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile(""), Target::Unknown);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("xteink_x4c"), Target::Unknown);
  EXPECT_EQ(release_asset_policy::targetForDeviceProfile("unknown"), Target::Unknown);
}

TEST(ReleaseAssetPolicy, OnlyC3TargetsUseTheValidatedLegacyUpdaterPath) {
  using release_asset_policy::hasValidatedC3OtaPath;
  using release_asset_policy::Target;
  EXPECT_TRUE(hasValidatedC3OtaPath(Target::X3));
  EXPECT_TRUE(hasValidatedC3OtaPath(Target::OriginalX4));
  EXPECT_FALSE(hasValidatedC3OtaPath(Target::X4Pro));
  EXPECT_FALSE(hasValidatedC3OtaPath(Target::X4Classic));
  EXPECT_FALSE(hasValidatedC3OtaPath(Target::Picco));
  EXPECT_FALSE(hasValidatedC3OtaPath(Target::Unknown));
}

TEST(ReleaseAssetPolicy, SelectsRuntimeC3AndCanonicalS3ProfilesWithoutFallback) {
  using release_asset_policy::Target;
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(true, true, nullptr), Target::X3);
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(true, false, nullptr), Target::OriginalX4);
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(false, false, "xteink_x4_pro"), Target::X4Pro);
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(false, false, "xteink_x4_classic"), Target::X4Classic);
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(false, false, "picco"), Target::Picco);
  EXPECT_EQ(release_asset_policy::targetForRuntimeProfile(false, false, "future_board"), Target::Unknown);
}

TEST(ReleaseAssetPolicy, UnsupportedProfilesAreRejectedBeforeNetworkCallback) {
  using release_asset_policy::NetworkCheckResult;
  using release_asset_policy::Target;
  int networkRequests = 0;
  auto fetch = [&networkRequests]() {
    ++networkRequests;
    return true;
  };

  struct S3Profile {
    const char* profileName;
    Target target;
  };
  const S3Profile s3Profiles[] = {
      {"xteink_x4_pro", Target::X4Pro},
      {"xteink_x4_classic", Target::X4Classic},
      {"picco", Target::Picco},
  };
  for (const auto& profile : s3Profiles) {
    const Target target = release_asset_policy::targetForRuntimeProfile(false, false, profile.profileName);
    EXPECT_EQ(target, profile.target);
    EXPECT_EQ(release_asset_policy::fetchReleaseIfSupported(target, fetch),
              NetworkCheckResult::UnsupportedTarget);
  }
  const Target unknown = release_asset_policy::targetForRuntimeProfile(false, false, "future_board");
  EXPECT_EQ(unknown, Target::Unknown);
  EXPECT_EQ(release_asset_policy::fetchReleaseIfSupported(unknown, fetch), NetworkCheckResult::UnsupportedTarget);
  EXPECT_EQ(networkRequests, 0);

  EXPECT_EQ(release_asset_policy::fetchReleaseIfSupported(Target::OriginalX4, fetch),
            NetworkCheckResult::NetworkSucceeded);
  EXPECT_EQ(networkRequests, 1);
}

TEST(ReleaseAssetPolicy, InstallationRejectsChangedOrUnsupportedDeviceIdentity) {
  using release_asset_policy::Target;
  EXPECT_TRUE(release_asset_policy::canInstallForCurrentTarget(Target::X3, Target::X3));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::X3, Target::OriginalX4));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::OriginalX4, Target::Unknown));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::X4Pro, Target::X4Pro));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::X4Classic, Target::X4Classic));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::X4Pro, Target::X4Classic));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::X4Classic, Target::X4Pro));
  EXPECT_FALSE(release_asset_policy::canInstallForCurrentTarget(Target::Picco, Target::Picco));
}

TEST(ReleaseAssetPolicy, UnknownTargetAndInvalidTagFailClosed) {
  char output[80];
  EXPECT_FALSE(release_asset_policy::expectedAssetName(release_asset_policy::Target::Unknown, "1.6.8", output,
                                                       sizeof(output)));
  EXPECT_FALSE(release_asset_policy::expectedAssetName(release_asset_policy::Target::Picco, "latest", output,
                                                       sizeof(output)));
}

TEST(ReleaseAssetPolicy, LegacyGenericAssetIsC3OnlyAndLimitedToOldReleases) {
  using release_asset_policy::Target;
  EXPECT_TRUE(release_asset_policy::permitsLegacyC3Asset(Target::X3, "v1.6.7"));
  EXPECT_TRUE(release_asset_policy::permitsLegacyC3Asset(Target::OriginalX4, "1.5.10"));
  EXPECT_FALSE(release_asset_policy::permitsLegacyC3Asset(Target::X3, "v1.6.8"));
  EXPECT_FALSE(release_asset_policy::permitsLegacyC3Asset(Target::X4Pro, "v1.6.7"));
  EXPECT_FALSE(release_asset_policy::permitsLegacyC3Asset(Target::X4Classic, "v1.6.7"));
  EXPECT_FALSE(release_asset_policy::permitsLegacyC3Asset(Target::Picco, "v1.6.7"));
}

TEST(ReleaseAssetPolicy, VersionGateRejectsMalformedVersionsAndOrdersPrereleases) {
  using release_asset_policy::isNewerVersion;
  EXPECT_TRUE(isNewerVersion("1.6.8-rc.1", "v1.6.8"));
  EXPECT_TRUE(isNewerVersion("1.6.8-rc.2", "1.6.8-rc.10"));
  EXPECT_TRUE(isNewerVersion("1.6.8-1", "1.6.8-alpha"));
  EXPECT_TRUE(isNewerVersion("1.6.7", "1.6.8"));
  EXPECT_FALSE(isNewerVersion("1.6.8", "1.6.8-rc.1"));
  EXPECT_FALSE(isNewerVersion("1.6.8-rc.01", "1.6.8-rc.2"));
  EXPECT_FALSE(isNewerVersion("1.6.8+build.1", "1.6.8+build.2"));
  EXPECT_FALSE(isNewerVersion("garbage", "v1.6.9"));
  EXPECT_FALSE(isNewerVersion("1.6.8", "not-a-version"));
}

TEST(ReleaseAssetPolicy, TrustedUrlMustMatchRepositoryTagAndAssetExactly) {
  using release_asset_policy::isTrustedAssetUrl;
  EXPECT_TRUE(isTrustedAssetUrl("v1.6.8", "firmware.bin",
                                "https://github.com/toshio2011/folio-nooir/releases/download/v1.6.8/firmware.bin"));
  EXPECT_FALSE(isTrustedAssetUrl("v1.6.8", "firmware.bin",
                                 "https://github.com/other/repo/releases/download/v1.6.8/firmware.bin"));
  EXPECT_FALSE(isTrustedAssetUrl("v1.6.8", "firmware.bin",
                                 "http://github.com/toshio2011/folio-nooir/releases/download/v1.6.8/firmware.bin"));
  EXPECT_FALSE(isTrustedAssetUrl("v1.6.8", "firmware.bin",
                                 "https://github.com/toshio2011/folio-nooir/releases/download/v1.6.8/other.bin"));
}

TEST(ReleaseAssetPolicy, ParsesOnlyWellFormedSha256ReleaseDigests) {
  char output[65];
  EXPECT_TRUE(release_asset_policy::parseSha256Digest(
      "sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", output));
  EXPECT_STREQ(output, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
  EXPECT_FALSE(release_asset_policy::parseSha256Digest("sha256:bad", output));
  EXPECT_FALSE(release_asset_policy::parseSha256Digest(
      "sha512:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", output));
}
