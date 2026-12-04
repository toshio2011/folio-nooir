add_executable(NearbyPositionSyncPolicyTest
  NearbyPositionSyncPolicyTest.cpp
  ${REPO_ROOT}/src/network/NearbyPositionSyncPolicy.cpp)
target_include_directories(NearbyPositionSyncPolicyTest PRIVATE ${REPO_ROOT}/src/network)
target_compile_features(NearbyPositionSyncPolicyTest PRIVATE cxx_std_20)
target_compile_options(NearbyPositionSyncPolicyTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(NearbyPositionSyncPolicyTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(NearbyPositionSyncPolicyTest)
