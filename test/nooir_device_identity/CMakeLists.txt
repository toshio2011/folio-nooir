add_executable(NooirDeviceIdentityTest NooirDeviceIdentityTest.cpp)
target_include_directories(NooirDeviceIdentityTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src
)
target_compile_definitions(NooirDeviceIdentityTest PRIVATE FREEINK_DEVICE_PICCO=1)
target_link_libraries(NooirDeviceIdentityTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(NooirDeviceIdentityTest)
