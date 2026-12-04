#include <gtest/gtest.h>

#include <SessionAckParser.h>

TEST(SyncSessionAckParser, ValidatesAcceptedAndRefusedIdsAsOneTransaction) {
  const char response[] =
      R"({"until":1791234567,"accepted_session_ids":["session-1","session_2"],"refused":[{"id":"session_2","reason":"conflict"}]})";
  std::vector<std::string> accepted{"stale"};
  std::vector<KOReaderRejectedSession> refused{{"stale", "invalid"}};
  EXPECT_EQ(KOReaderSessionAckParser::parse(response, sizeof(response) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::OK);
  EXPECT_EQ(accepted, (std::vector<std::string>{"session-1", "session_2"}));
  ASSERT_EQ(refused.size(), 1u);
  EXPECT_EQ(refused[0].id, "session_2");
  EXPECT_EQ(refused[0].reason, "conflict");
}

TEST(SyncSessionAckParser, RejectsUnknownMalformedOrDuplicateAcknowledgmentsWithoutChangingOutputs) {
  std::vector<std::string> accepted{"keep"};
  std::vector<KOReaderRejectedSession> refused{{"keep", "future"}};
  const char unknown[] = R"({"accepted_session_ids":["session-1"],"refused":[{"id":"other","reason":"conflict"}]})";
  EXPECT_EQ(KOReaderSessionAckParser::parse(unknown, sizeof(unknown) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_SCHEMA);
  EXPECT_EQ(accepted, (std::vector<std::string>{"keep"}));
  ASSERT_EQ(refused.size(), 1u);
  EXPECT_EQ(refused[0].id, "keep");

  const char duplicate[] = R"({"accepted_session_ids":["session-1","session-1"]})";
  EXPECT_EQ(KOReaderSessionAckParser::parse(duplicate, sizeof(duplicate) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_SCHEMA);
  const char reason[] = R"({"accepted_session_ids":["session-1"],"refused":[{"id":"session-1","reason":"retry"}]})";
  EXPECT_EQ(KOReaderSessionAckParser::parse(reason, sizeof(reason) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_SCHEMA);
}

TEST(SyncSessionAckParser, BoundsResponseAndAcceptedIdCount) {
  std::string oversized(KOReaderSessionAckParser::MAX_RESPONSE_BYTES + 1, ' ');
  std::vector<std::string> accepted;
  std::vector<KOReaderRejectedSession> refused;
  EXPECT_EQ(KOReaderSessionAckParser::parse(oversized.data(), oversized.size(), accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_SCHEMA);
  const char malformed[] = "{";
  EXPECT_EQ(KOReaderSessionAckParser::parse(malformed, sizeof(malformed) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_JSON);
  const char noAcknowledgments[] = R"({"until":1})";
  EXPECT_EQ(KOReaderSessionAckParser::parse(noAcknowledgments, sizeof(noAcknowledgments) - 1, accepted, refused),
            KOReaderSessionAckParser::Result::INVALID_SCHEMA);
}
