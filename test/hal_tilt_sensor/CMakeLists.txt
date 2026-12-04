add_executable(HalTiltSensorTest
  HalTiltSensorTest.cpp
  ${REPO_ROOT}/lib/hal/HalTiltSensor.cpp
)
target_include_directories(HalTiltSensorTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/hal
)
target_compile_definitions(HalTiltSensorTest PRIVATE FREEINK_DEVICE_PICCO=1)
target_link_libraries(HalTiltSensorTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)
gtest_discover_tests(HalTiltSensorTest)
