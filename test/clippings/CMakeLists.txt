add_executable(ClipFileAnnotationTest
  ClipFileAnnotationTest.cpp
  ${REPO_ROOT}/test/sync_pending/SyncPendingTestRecorder.cpp
  ${REPO_ROOT}/src/util/ClipFile.cpp
  ${REPO_ROOT}/src/util/BookmarkUtil.cpp
)
file(GLOB ARDUINOJSON_INCLUDE_CANDIDATES
  "${REPO_ROOT}/.pio/libdeps/*/ArduinoJson/src"
)
if(NOT ARDUINOJSON_INCLUDE_CANDIDATES)
  message(FATAL_ERROR "ArduinoJson is not installed yet; run the firmware dependency setup before host tests")
endif()
list(GET ARDUINOJSON_INCLUDE_CANDIDATES 0 ARDUINOJSON_INCLUDE_DIR)
target_include_directories(ClipFileAnnotationTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/sync_pending
  ${ARDUINOJSON_INCLUDE_DIR}
  ${REPO_ROOT}/src/util
)
target_compile_definitions(ClipFileAnnotationTest PRIVATE
  ARDUINOJSON_ENABLE_ARDUINO_STRING=1
  ARDUINOJSON_ENABLE_ARDUINO_STREAM=0
)
target_link_libraries(ClipFileAnnotationTest PRIVATE crosspoint_test_common)
add_test(NAME ClipFileAnnotationTest COMMAND ClipFileAnnotationTest)
