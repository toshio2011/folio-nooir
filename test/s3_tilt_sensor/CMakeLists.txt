add_executable(S3TiltSensorTest
  HalTiltSensorTest.cpp
  ${CMAKE_CURRENT_LIST_DIR}/../../lib/hal/HalTiltSensor.cpp
)
target_link_libraries(S3TiltSensorTest PRIVATE crosspoint_test_common GTest::gtest_main)
target_include_directories(S3TiltSensorTest PRIVATE
  ${CMAKE_CURRENT_LIST_DIR}/stubs
  ${CMAKE_CURRENT_LIST_DIR}/../../lib/hal
)
gtest_discover_tests(S3TiltSensorTest)
