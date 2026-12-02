# ArduinoJson is fetched at the root test scope at the same pinned version as firmware.

add_executable(SettingsPersistenceTest
  SettingsPersistenceTest.cpp
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
)
target_include_directories(SettingsPersistenceTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${ARDUINOJSON_INCLUDE_DIR}
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/lib/Serialization
)
target_compile_definitions(SettingsPersistenceTest PRIVATE
  ARDUINOJSON_ENABLE_ARDUINO_STRING=1
  ARDUINOJSON_ENABLE_ARDUINO_STREAM=0
)
target_link_libraries(SettingsPersistenceTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(SettingsPersistenceTest)
