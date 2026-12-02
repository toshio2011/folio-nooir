# ArduinoJson is fetched at the root test scope at the same pinned version as firmware.

add_executable(BookStateStoreTest
  BookStateStoreTest.cpp
  BookMetadataOverridesTest.cpp
  ReadingJournalStoreTest.cpp
  ${REPO_ROOT}/test/sync_pending/SyncPendingTestRecorder.cpp
  ${REPO_ROOT}/src/BookMetadataOverridesStore.cpp
  ${REPO_ROOT}/src/ReadingJournalStore.cpp
  ${REPO_ROOT}/src/BookReviewStore.cpp
  ${REPO_ROOT}/src/BookStateStore.cpp
  ${REPO_ROOT}/src/util/StatisticsDate.cpp
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp
)
target_include_directories(BookStateStoreTest BEFORE PRIVATE
  ${REPO_ROOT}/test/recent_books_store/stubs
  ${REPO_ROOT}/test/sync_pending
  ${ARDUINOJSON_INCLUDE_DIR}
  ${REPO_ROOT}/lib/Serialization
)
target_compile_definitions(BookStateStoreTest PRIVATE
  ARDUINOJSON_ENABLE_ARDUINO_STRING=1
  ARDUINOJSON_ENABLE_ARDUINO_STREAM=0
)
target_link_libraries(BookStateStoreTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookStateStoreTest)
