#include <gtest/gtest.h>

#include <cstring>

#include "ReleaseAssetPolicy.h"

TEST(ReleaseAssetPolicy, GeneratesExactVersionedAssetNamesForAllTargets) {
  struct Case {
    release_asset_policy::Target target;
    const char* expected;
  };
  const Case cases[] = {
      {release_asset_policy::Target::X3, "folio-nooir-1.6.8-x3-x4.bin"},
      {release_asset_policy::Target::OriginalX4, "folio-nooir-1.6.8-x3-x4.bin"},
      {release_asset_policy::Target::X4Pro, "folio-nooir-1.6.8-x4pro.bin"},
      {release_asset_policy::Target::X4Classic, "folio-nooir-1.6.8-x4c.bin"},
      {release_asset_policy::Target::Picco, "folio-nooir-1.6.8-picco.bin"},
  };
  for (const auto& item : cases) {
    char output[80];
    ASSERT_TRUE(release_asset_policy::expectedAssetName(item.target, "v1.6.8", output, sizeof(output)));
    EXPECT_STREQ(output, item.expected);
  }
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
