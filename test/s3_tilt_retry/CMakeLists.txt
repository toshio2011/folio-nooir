add_executable(S3TiltRetryTest
  HalTiltRetryTest.cpp
  ${REPO_ROOT}/lib/hal/HalTiltSensor.cpp
)
target_link_libraries(S3TiltRetryTest PRIVATE crosspoint_test_common GTest::gtest_main)
target_include_directories(S3TiltRetryTest PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/stubs
  ${REPO_ROOT}/lib/hal
)
target_compile_definitions(S3TiltRetryTest PRIVATE NOOIR_S3_SDK_COMPAT=1)
gtest_discover_tests(S3TiltRetryTest)
