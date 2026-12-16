add_executable(AssetCatalogTest
  AssetCatalogTest.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/ResourcePackageAdapter.cpp
  ${REPO_ROOT}/lib/ResourcePackageBridge/ResourcePackageBridge.cpp
)
target_include_directories(AssetCatalogTest PRIVATE
  ${REPO_ROOT}/lib/AssetCatalog
  ${REPO_ROOT}/lib/ResourcePackageBridge
)
target_compile_definitions(AssetCatalogTest PRIVATE ASSET_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_link_libraries(AssetCatalogTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(AssetCatalogTest)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
add_executable(AuthenticatedAssetCatalogTest
  AuthenticatedCatalogTest.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AuthenticatedCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp
)
target_include_directories(AuthenticatedAssetCatalogTest PRIVATE
  ${REPO_ROOT}/lib/AssetCatalog
)
target_compile_definitions(AuthenticatedAssetCatalogTest PRIVATE
  ASSET_SIGNING_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/dev-signature-v1"
)
target_link_libraries(AuthenticatedAssetCatalogTest PRIVATE crosspoint_test_common GTest::gtest_main OpenSSL::Crypto)
gtest_discover_tests(AuthenticatedAssetCatalogTest)

add_executable(AssetCatalogSequenceStoreTest
  SequenceStoreTest.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp)
target_include_directories(AssetCatalogSequenceStoreTest PRIVATE
  ${REPO_ROOT}/lib/AssetCatalog)
target_link_libraries(AssetCatalogSequenceStoreTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(AssetCatalogSequenceStoreTest)
