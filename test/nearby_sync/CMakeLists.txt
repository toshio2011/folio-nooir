add_executable(NearbyPositionSyncPolicyTest
  NearbyPositionSyncPolicyTest.cpp
  ${REPO_ROOT}/src/network/NearbyPositionSyncPolicy.cpp)
target_include_directories(NearbyPositionSyncPolicyTest PRIVATE ${REPO_ROOT}/src/network)
target_compile_features(NearbyPositionSyncPolicyTest PRIVATE cxx_std_20)
target_compile_options(NearbyPositionSyncPolicyTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(NearbyPositionSyncPolicyTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(NearbyPositionSyncPolicyTest)

add_executable(NearbyStatsSyncTest
  NearbyStatsSyncPolicyTest.cpp
  NearbyStatsSnapshotStoreTest.cpp
  ${REPO_ROOT}/src/network/NearbyStatsSyncPolicy.cpp
  ${REPO_ROOT}/src/sync/NearbyStatsSnapshotStore.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp)
target_include_directories(NearbyStatsSyncTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_pending/stubs
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/src/sync
  ${REPO_ROOT}/lib/HyphenationPack)
target_compile_features(NearbyStatsSyncTest PRIVATE cxx_std_20)
target_compile_options(NearbyStatsSyncTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_compile_definitions(NearbyStatsSyncTest PRIVATE SIMULATOR)
target_link_libraries(NearbyStatsSyncTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(NearbyStatsSyncTest)
