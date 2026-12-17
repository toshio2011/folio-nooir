add_executable(PluginHubOfflineTest
  PluginHubOfflineTest.cpp
  AuthenticatedPluginInventoryTest.cpp
  PluginBundleTransactionTest.cpp
  PluginBundleHalStorageTest.cpp
  PluginPackageVerifierTest.cpp
  PluginHubLocalInstallTest.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleHalStorage.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleTransaction.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubOffline.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubManifestReader.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubLocalScanner.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginPackageVerifier.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubLocalInstall.cpp
  ${REPO_ROOT}/lib/JsonParser/StreamingJsonParser.cpp)
target_include_directories(PluginHubOfflineTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_include_directories(PluginHubOfflineTest PRIVATE
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/lib/JsonParser)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
target_link_libraries(PluginHubOfflineTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(PluginHubOfflineTest)

add_executable(SignedPluginInventoryTest
  SignedPluginInventoryTest.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubActions.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubLocalInstall.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleHalStorage.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleTransaction.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubOffline.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubManifestReader.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginPackageVerifier.cpp
  ${REPO_ROOT}/lib/JsonParser/StreamingJsonParser.cpp
  ${REPO_ROOT}/lib/PluginHub/SignedPluginInventory.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AuthenticatedCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp
)
target_include_directories(SignedPluginInventoryTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/lib/JsonParser
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/lib/AssetCatalog
)
target_link_libraries(SignedPluginInventoryTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(SignedPluginInventoryTest)

find_program(PLUGIN_HUB_NODE NAMES node nodejs)
if(PLUGIN_HUB_NODE)
  add_test(NAME PluginCompanionHost COMMAND ${PLUGIN_HUB_NODE} ${CMAKE_CURRENT_SOURCE_DIR}/companion_host_test.cjs)
endif()
