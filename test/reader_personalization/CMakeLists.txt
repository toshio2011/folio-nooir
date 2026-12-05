add_executable(reader_personalization_test ReaderPersonalizationTest.cpp)
target_include_directories(reader_personalization_test PRIVATE ${REPO_ROOT})
target_link_libraries(reader_personalization_test PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(reader_personalization_test)

file(GLOB ARDUINOJSON_INCLUDE_CANDIDATES
  "${REPO_ROOT}/.pio/libdeps/*/ArduinoJson/src"
)
if(NOT ARDUINOJSON_INCLUDE_CANDIDATES)
  message(FATAL_ERROR "ArduinoJson is not installed yet; run the firmware dependency setup before host tests")
endif()
list(GET ARDUINOJSON_INCLUDE_CANDIDATES 0 ARDUINOJSON_INCLUDE_DIR)

add_executable(reader_personalization_store_test
  StorePersistenceTest.cpp
  ${REPO_ROOT}/src/ReaderPersonalizationStore.cpp
)
target_include_directories(reader_personalization_store_test BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${ARDUINOJSON_INCLUDE_DIR}
  ${REPO_ROOT}
)
target_compile_definitions(reader_personalization_store_test PRIVATE READER_PERSONALIZATION_HOST_TEST=1)
target_link_libraries(reader_personalization_store_test PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(reader_personalization_store_test)
