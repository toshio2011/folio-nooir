add_executable(NearbyTransferTest
  NearbyTransferPolicyTest.cpp
  NearbyResumePolicyTest.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
  ${REPO_ROOT}/src/network/NearbyResumePolicy.cpp
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/src/NearbyTransfer.cpp
)
target_include_directories(NearbyTransferTest PRIVATE
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/include
)
target_compile_definitions(NearbyTransferTest PRIVATE SIMULATOR)
target_compile_options(NearbyTransferTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_link_libraries(NearbyTransferTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(NearbyTransferTest)
