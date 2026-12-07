add_executable(PluginHubOfflineTest
  PluginHubOfflineTest.cpp
  ${REPO_ROOT}/lib/PluginHub/PluginHubOffline.cpp)
target_include_directories(PluginHubOfflineTest PRIVATE ${REPO_ROOT}/lib/PluginHub)
target_link_libraries(PluginHubOfflineTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(PluginHubOfflineTest)
