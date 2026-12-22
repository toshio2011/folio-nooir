#include <gtest/gtest.h>

#include <cstring>

#include "SyncV1FileGrantService.h"

namespace {
using namespace SyncV1FileGrantService;

SyncV1RemoteContract::FileGrant sampleGrant() {
  SyncV1RemoteContract::FileGrant grant{};
  std::strcpy(grant.grantId, "0123456789abcdef0123456789abcdef");
  grant.operation = SyncV1RemoteContract::FileOperation::DownloadToDevice;
  return grant;
}

TEST(SyncV1FileGrantService, FailedTransferRemainsUnacknowledgedAndCanBeRetried) {
  SyncV1Https::Session session;
  session.mayReceiveFileGrants = true;
  size_t completed = 99;
  size_t acknowledgements = 0;
  bool transferSucceeds = false;
  const auto fetch = [](const auto&, uint64_t, auto& grants, size_t& count, const bool*) {
    grants[0] = sampleGrant();
    count = 1;
    return true;
  };
  const auto transfer = [&](const auto&, const auto&, const bool*) { return transferSucceeds; };
  const auto acknowledge = [&](const auto&, const auto& grant, const bool*) {
    EXPECT_STREQ(grant.grantId, "0123456789abcdef0123456789abcdef");
    ++acknowledgements;
    return true;
  };

  EXPECT_EQ(processWith(session, 100, completed, nullptr, fetch, transfer, acknowledge), Result::TransferFailed);
  EXPECT_EQ(completed, 0u);
  EXPECT_EQ(acknowledgements, 0u);

  transferSucceeds = true;
  EXPECT_EQ(processWith(session, 101, completed, nullptr, fetch, transfer, acknowledge), Result::Completed);
  EXPECT_EQ(completed, 1u);
  EXPECT_EQ(acknowledgements, 1u);
}

TEST(SyncV1FileGrantService, FailedAcknowledgementDoesNotReportCompletion) {
  SyncV1Https::Session session;
  session.mayReceiveFileGrants = true;
  size_t completed = 99;
  const auto fetch = [](const auto&, uint64_t, auto& grants, size_t& count, const bool*) {
    grants[0] = sampleGrant();
    count = 1;
    return true;
  };
  const auto transfer = [](const auto&, const auto&, const bool*) { return true; };
  const auto acknowledge = [](const auto&, const auto&, const bool*) { return false; };

  EXPECT_EQ(processWith(session, 100, completed, nullptr, fetch, transfer, acknowledge), Result::AcknowledgementFailed);
  EXPECT_EQ(completed, 0u);
}

TEST(SyncV1FileGrantService, RejectsUnscopedSessionBeforeFetching) {
  SyncV1Https::Session session;
  size_t completed = 99;
  bool fetched = false;
  const auto fetch = [&](const auto&, uint64_t, auto&, size_t&, const bool*) {
    fetched = true;
    return true;
  };
  EXPECT_EQ(processWith(
                session, 100, completed, nullptr, fetch, [](const auto&, const auto&, const bool*) { return true; },
                [](const auto&, const auto&, const bool*) { return true; }),
            Result::Unauthorized);
  EXPECT_EQ(completed, 0u);
  EXPECT_FALSE(fetched);
}
}  // namespace
