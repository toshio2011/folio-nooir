function(add_nooir_device_identity_test target profile_define)
  add_executable(${target} NooirDeviceIdentityTest.cpp)
  target_include_directories(${target} BEFORE PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/stubs
    ${REPO_ROOT}/src
  )
  target_compile_definitions(${target} PRIVATE ${profile_define})
  target_link_libraries(${target} PRIVATE crosspoint_test_common GTest::gtest_main)
  gtest_discover_tests(${target} TEST_PREFIX "${target}.")
endfunction()

add_nooir_device_identity_test(NooirDeviceIdentityFirmwareTest FREEINK_DEVICE_PICCO=1)
add_nooir_device_identity_test(NooirDeviceIdentitySimulatorTest SIMULATOR_DEVICE_PICCO)
