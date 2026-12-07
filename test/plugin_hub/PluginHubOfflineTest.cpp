#include <gtest/gtest.h>

#include <cstdio>

#include "PluginHubOffline.h"

namespace {

using namespace PluginHubOffline;

DescriptorView makeDescriptor(const char* id = "sample.plugin", const char* name = "Sample plugin",
                              const char* version = "1.0.0", const uint32_t capabilities = ReaderMetadataRead) {
  return {id, name, version, capabilities};
}

TEST(PluginHubOffline, CatalogIsBoundedAndOwnsItsMetadata) {
  Catalog catalog;
  char mutableId[] = "sample.plugin";
  ASSERT_EQ(catalog.add({mutableId, "Sample plugin", "1.0.0", ReaderMetadataRead}), Result::Ok);
  mutableId[0] = 'X';

  ASSERT_EQ(catalog.size(), 1u);
  ASSERT_NE(catalog.find("sample.plugin"), nullptr);
  EXPECT_STREQ(catalog.at(0)->id, "sample.plugin");
  EXPECT_EQ(catalog.at(kMaxEntries), nullptr);

  for (size_t i = 1; i < kMaxEntries; ++i) {
    char uniqueId[kIdCapacity];
    snprintf(uniqueId, sizeof(uniqueId), "entry-%u", static_cast<unsigned>(i));
    ASSERT_EQ(catalog.add({uniqueId, "Name", "1.0.0", 0}), Result::Ok);
  }
  EXPECT_EQ(catalog.add(makeDescriptor("overflow")), Result::CatalogFull);
}

TEST(PluginHubOffline, RejectsInvalidOrUnknownMetadata) {
  Catalog catalog;
  EXPECT_EQ(catalog.add(makeDescriptor("../path")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("bad id")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "control\nname")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "v1?", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1..0", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0.0-beta", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0.0+build", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0", 1u << 31)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id")), Result::Ok);
  EXPECT_EQ(catalog.add(makeDescriptor("id")), Result::DuplicateId);

  Catalog versionBoundaries;
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("zero", "name", "0.0.0", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("large", "name", "10.200.3", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("leading-zero", "name", "0001.02.0003", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("overflow", "name", "4294967296.0.0", 0)), Result::InvalidDescriptor);
}

TEST(PluginHubOffline, AllExecutionAndMutationRemainDisabled) {
  Catalog catalog;
  ASSERT_EQ(catalog.add(makeDescriptor()), Result::Ok);
  RuntimePolicy policy;

  EXPECT_FALSE(RuntimePolicy::remoteInstallEnabled());
  EXPECT_FALSE(RuntimePolicy::packageMutationEnabled());
  EXPECT_FALSE(RuntimePolicy::executionEnabled());
  EXPECT_FALSE(RuntimePolicy::eventDispatchEnabled());
  EXPECT_EQ(policy.setEnabled(catalog, "sample.plugin", true), Result::DisabledByPolicy);
  EXPECT_EQ(policy.setEnabled(catalog, "missing", false), Result::NotFound);
  EXPECT_EQ(policy.install("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.update("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.remove("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.dispatchReaderEvent("sample.plugin", 1, 1), Result::DisabledByPolicy);
}

}  // namespace
