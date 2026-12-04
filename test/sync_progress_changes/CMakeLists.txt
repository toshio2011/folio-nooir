add_executable(SyncProgressChangesTest
  SyncProgressChangesTest.cpp
  ${REPO_ROOT}/lib/KOReaderSync/ProgressChangeFeed.cpp
)
target_include_directories(SyncProgressChangesTest BEFORE PRIVATE
  ${ARDUINOJSON_INCLUDE_DIR}
  ${REPO_ROOT}/lib/KOReaderSync
  ${REPO_ROOT}/lib/Memory
)
target_compile_features(SyncProgressChangesTest PRIVATE cxx_std_20)
target_compile_options(SyncProgressChangesTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(SyncProgressChangesTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncProgressChangesTest)
