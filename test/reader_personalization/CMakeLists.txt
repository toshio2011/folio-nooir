add_executable(reader_personalization_test ReaderPersonalizationTest.cpp)
target_include_directories(reader_personalization_test PRIVATE ${REPO_ROOT})
target_link_libraries(reader_personalization_test PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(reader_personalization_test)

add_executable(reader_personalization_store_test
  StorePersistenceTest.cpp
  ${REPO_ROOT}/src/ReaderPersonalizationStore.cpp
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
)
target_include_directories(reader_personalization_store_test BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/settings_persistence/stubs
  # CI installs the pinned ArduinoJson 7.4.2 dependency from platformio.ini
  # before CMake runs; reuse that copy for host persistence tests.
  ${REPO_ROOT}/.pio/libdeps/default/ArduinoJson/src
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}
)
target_compile_definitions(reader_personalization_store_test PRIVATE
  READER_PERSONALIZATION_HOST_TEST=1
  ARDUINOJSON_ENABLE_ARDUINO_STRING=1
  ARDUINOJSON_ENABLE_ARDUINO_STREAM=0
  READER_PERSONALIZATION_FIXTURE_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/fixtures\"
)
target_link_libraries(reader_personalization_store_test PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(reader_personalization_store_test)
