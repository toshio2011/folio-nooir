add_executable(SyncV1PairingTest
  SyncV1PairingTest.cpp
  ${REPO_ROOT}/src/network/SyncV1Pairing.cpp
  ${REPO_ROOT}/src/network/SyncV1Https.cpp
  ${REPO_ROOT}/src/network/SyncV1RemoteContract.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
  ${REPO_ROOT}/src/util/UrlUtils.cpp
)
target_include_directories(SyncV1PairingTest PRIVATE
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/SyncContract
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_link_libraries(SyncV1PairingTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncV1PairingTest)

add_executable(SyncV1RemoteContractTest
  SyncV1RemoteContractTest.cpp
  ${REPO_ROOT}/src/network/SyncV1RemoteContract.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
)
target_include_directories(SyncV1RemoteContractTest PRIVATE
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/src/network
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_link_libraries(SyncV1RemoteContractTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncV1RemoteContractTest)

add_executable(SyncV1FileGrantServiceTest SyncV1FileGrantServiceTest.cpp)
target_include_directories(SyncV1FileGrantServiceTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/SyncContract
)
target_link_libraries(SyncV1FileGrantServiceTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncV1FileGrantServiceTest)

add_executable(SyncV1PluginActionServiceTest SyncV1PluginActionServiceTest.cpp)
target_include_directories(SyncV1PluginActionServiceTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/lib/SyncContract
)
target_link_libraries(SyncV1PluginActionServiceTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(SyncV1PluginActionServiceTest)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
add_executable(NearbyVerifiedReceiveTest
  NearbyVerifiedReceiveTest.cpp
  ${REPO_ROOT}/src/network/NearbyVerifiedReceive.cpp
  ${REPO_ROOT}/src/network/SyncV1FileGrantService.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
  ${REPO_ROOT}/src/network/SyncV1Https.cpp
  ${REPO_ROOT}/src/network/SyncV1RemoteContract.cpp
  ${REPO_ROOT}/src/util/UrlUtils.cpp
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/src/NearbyTransfer.cpp
)
target_include_directories(NearbyVerifiedReceiveTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_files/stubs
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/SyncContract
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/include
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_compile_definitions(NearbyVerifiedReceiveTest PRIVATE SIMULATOR)
target_link_libraries(NearbyVerifiedReceiveTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(NearbyVerifiedReceiveTest)

add_executable(SyncV1PendingTest
  SyncV1PendingTest.cpp
  ${REPO_ROOT}/src/sync/SyncV1Pending.cpp
  ${REPO_ROOT}/src/sync/SyncV1Outbox.cpp
  ${REPO_ROOT}/src/sync/SyncPending.cpp
  ${REPO_ROOT}/src/sync/SyncState.cpp
  ${REPO_ROOT}/src/sync/SyncParked.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/src/network/SyncV1Https.cpp
  ${REPO_ROOT}/src/network/SyncV1RemoteContract.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
  ${REPO_ROOT}/src/util/UrlUtils.cpp
  ${REPO_ROOT}/lib/SyncContract/SyncContract.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/src/NearbyTransfer.cpp
)
target_include_directories(SyncV1PendingTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_pending/stubs
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_parked/stubs
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/sync
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/lib/SyncContract
  ${REPO_ROOT}/lib/HyphenationPack
  ${REPO_ROOT}/freeink-sdk/libs/network/NearbyTransfer/include
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_compile_definitions(SyncV1PendingTest PRIVATE SIMULATOR)
target_link_libraries(SyncV1PendingTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(SyncV1PendingTest)

add_executable(SyncV1SnapshotTest
  SyncV1SnapshotTest.cpp
  ${REPO_ROOT}/src/sync/SyncV1Snapshot.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/src/sync/SyncV1Outbox.cpp
  ${REPO_ROOT}/lib/SyncContract/SyncContract.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
)
target_include_directories(SyncV1SnapshotTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_files/stubs
  ${REPO_ROOT}/src/sync
  ${REPO_ROOT}/lib/SyncContract
  ${REPO_ROOT}/lib/HyphenationPack
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_link_libraries(SyncV1SnapshotTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(SyncV1SnapshotTest)

add_executable(SyncV1RelayDevice
  RelayDeviceBridge.cpp
  ${REPO_ROOT}/src/network/SyncV1Pairing.cpp
  ${REPO_ROOT}/src/network/SyncV1Https.cpp
  ${REPO_ROOT}/src/network/SyncV1RemoteContract.cpp
  ${REPO_ROOT}/src/network/NearbyTransferPolicy.cpp
  ${REPO_ROOT}/src/util/UrlUtils.cpp
  ${REPO_ROOT}/src/sync/SyncV1Snapshot.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/src/sync/SyncV1Outbox.cpp
  ${REPO_ROOT}/lib/SyncContract/SyncContract.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
)
target_include_directories(SyncV1RelayDevice PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/../sync_files/stubs
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
  ${REPO_ROOT}/src/sync
  ${REPO_ROOT}/lib/SyncContract
  ${REPO_ROOT}/lib/HyphenationPack
  ${ARDUINOJSON_INCLUDE_DIR}
)
target_link_libraries(SyncV1RelayDevice PRIVATE crosspoint_test_common OpenSSL::Crypto)
