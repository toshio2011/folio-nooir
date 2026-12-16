add_executable(PluginHubOfflineTest
  PluginHubOfflineTest.cpp
  PluginBundleTransactionTest.cpp
  PluginBundleHalStorageTest.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleHalStorage.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginBundleTransaction.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubOffline.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubManifestReader.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubLocalScanner.cpp
  ${REPO_ROOT}/lib/JsonParser/StreamingJsonParser.cpp)
target_include_directories(PluginHubOfflineTest BEFORE PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs)
target_include_directories(PluginHubOfflineTest PRIVATE
  ${REPO_ROOT}/lib/PluginHub
  ${REPO_ROOT}/lib/JsonParser)
target_link_libraries(PluginHubOfflineTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PluginHubOfflineTest)

# Native verifier uses the same OpenSSL backend as the SDL simulator. The
# focused CI workflow always installs OpenSSL and runs this suite.
find_package(OpenSSL QUIET)
if(OpenSSL_FOUND)
  target_sources(PluginHubOfflineTest PRIVATE
    PluginPackageVerifierTest.cpp
    PluginHubLocalInstallTest.cpp
    ${REPO_ROOT}/lib/PluginHub/PluginPackageVerifier.cpp
    ${REPO_ROOT}/lib/PluginHub/PluginHubLocalInstall.cpp)
  target_link_libraries(PluginHubOfflineTest PRIVATE OpenSSL::Crypto)
else()
  message(WARNING "OpenSSL not available: PluginPackageVerifierTest requires the focused plugin workflow")
endif()
