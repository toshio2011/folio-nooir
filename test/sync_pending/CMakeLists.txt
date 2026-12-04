add_executable(SyncPendingTest
 SyncPendingTest.cpp
 SyncProgressFeedTest.cpp
 SyncSessionsTest.cpp
 SyncSessionAckParserTest.cpp
 ${REPO_ROOT}/src/sync/SyncFiles.cpp
 ${REPO_ROOT}/src/sync/SyncPending.cpp
 ${REPO_ROOT}/src/sync/SyncProgressFeed.cpp
 ${REPO_ROOT}/src/sync/SyncSessions.cpp
 ${REPO_ROOT}/lib/KOReaderSync/SessionAckParser.cpp
 ${REPO_ROOT}/src/sync/SyncState.cpp
 ${REPO_ROOT}/src/sync/SyncParked.cpp
 ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
)
target_include_directories(SyncPendingTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs
                           ${CMAKE_CURRENT_SOURCE_DIR}/../sync_parked/stubs ${REPO_ROOT}/src/sync
                           ${REPO_ROOT}/lib/KOReaderSync ${ARDUINOJSON_INCLUDE_DIR}
                           ${REPO_ROOT}/lib/HyphenationPack ${REPO_ROOT}/lib/Memory)
target_compile_definitions(SyncPendingTest PRIVATE SIMULATOR)
target_link_libraries(SyncPendingTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncPendingTest)
