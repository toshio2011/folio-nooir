add_executable(SyncFilesTest
 SyncFilesTest.cpp
 ${REPO_ROOT}/src/sync/SyncFiles.cpp
 ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
)
target_include_directories(SyncFilesTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/stubs ${REPO_ROOT}/src/sync
                           ${REPO_ROOT}/lib/HyphenationPack)
target_link_libraries(SyncFilesTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncFilesTest)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
add_executable(SyncV1OutboxTest
  SyncV1OutboxTest.cpp
  ${REPO_ROOT}/src/sync/SyncV1Outbox.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/lib/SyncContract/SyncContract.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
)
target_include_directories(SyncV1OutboxTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src/sync
  ${REPO_ROOT}/lib/SyncContract
  ${REPO_ROOT}/lib/HyphenationPack
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_link_libraries(SyncV1OutboxTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(SyncV1OutboxTest)
