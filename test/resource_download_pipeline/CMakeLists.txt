find_package(OpenSSL REQUIRED COMPONENTS Crypto)

add_executable(ResourceDownloadPipelineTest
  ResourceDownloadPipelineTest.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/AuthenticatedResourceInstall.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AuthenticatedCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp
  ${REPO_ROOT}/lib/AssetCatalog/ResourcePackageAdapter.cpp
  ${REPO_ROOT}/lib/ResourcePackageBridge/ResourcePackageBridge.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ResourceDownloadPipeline.cpp
)
target_include_directories(ResourceDownloadPipelineTest BEFORE PRIVATE stubs)
target_include_directories(ResourceDownloadPipelineTest PRIVATE
  ${REPO_ROOT}/lib/ResourceTransfer
  ${REPO_ROOT}/lib/ResourcePackageBridge
  ${REPO_ROOT}/lib/AssetCatalog
)
target_link_libraries(ResourceDownloadPipelineTest PRIVATE crosspoint_test_common OpenSSL::Crypto)
add_test(NAME ResourceDownloadPipelineTest COMMAND ResourceDownloadPipelineTest)

add_executable(AuthenticatedResourceInstallTest
  AuthenticatedResourceInstallTest.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/AuthenticatedResourceInstall.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ResourceDownloadPipeline.cpp
${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AuthenticatedCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp
  ${REPO_ROOT}/lib/AssetCatalog/ResourcePackageAdapter.cpp
  ${REPO_ROOT}/lib/ResourcePackageBridge/ResourcePackageBridge.cpp
)
target_include_directories(AuthenticatedResourceInstallTest BEFORE PRIVATE stubs)
target_include_directories(AuthenticatedResourceInstallTest PRIVATE
  ${REPO_ROOT}/lib/ResourceTransfer
  ${REPO_ROOT}/lib/AssetCatalog
  ${REPO_ROOT}/lib/ResourcePackageBridge
)
target_link_libraries(AuthenticatedResourceInstallTest PRIVATE crosspoint_test_common OpenSSL::Crypto)
add_test(NAME AuthenticatedResourceInstallTest COMMAND AuthenticatedResourceInstallTest)

add_executable(ResourceDownloadPipelineAdapterTest
  PlatformSha256Test.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ResourceDownloadAdapters.cpp
)
target_include_directories(ResourceDownloadPipelineAdapterTest BEFORE PRIVATE stubs)
target_include_directories(ResourceDownloadPipelineAdapterTest PRIVATE
  ${REPO_ROOT}/lib/ResourceTransfer
  ${REPO_ROOT}/lib/ResourcePackageBridge
)
target_link_libraries(ResourceDownloadPipelineAdapterTest PRIVATE crosspoint_test_common OpenSSL::Crypto)
add_test(NAME ResourceDownloadPipelineAdapterTest COMMAND ResourceDownloadPipelineAdapterTest)

add_executable(Schema2ResourceInstallFixtureTest
  Schema2ResourceInstallFixtureTest.cpp
  ${REPO_ROOT}/lib/JsonParser/ReleaseAssetPolicy.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/AuthenticatedResourceInstall.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ExistingCategoryInstallerRoutes.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ResourceDownloadPipeline.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AuthenticatedCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/SequenceStore.cpp
  ${REPO_ROOT}/lib/AssetCatalog/ResourcePackageAdapter.cpp
  ${REPO_ROOT}/lib/ResourcePackageBridge/ResourcePackageBridge.cpp
)
target_include_directories(Schema2ResourceInstallFixtureTest BEFORE PRIVATE schema2-stubs)
target_include_directories(Schema2ResourceInstallFixtureTest PRIVATE
  ${REPO_ROOT}/src/util
  ${REPO_ROOT}/lib/EpdFont
  ${REPO_ROOT}/lib/JsonParser
  ${REPO_ROOT}/lib/ResourceTransfer
  ${REPO_ROOT}/lib/ResourcePackageBridge
  ${REPO_ROOT}/lib/AssetCatalog
)
target_compile_definitions(Schema2ResourceInstallFixtureTest PRIVATE
  NOOIR_SCHEMA2_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures/schema2-test-only"
  NOOIR_NATIVE_FONT_FIXTURE_DIR="${REPO_ROOT}/resources/fonts/native"
  FREEINK_CAP_NATIVE_FONTS=1
)
target_link_libraries(Schema2ResourceInstallFixtureTest PRIVATE crosspoint_test_common OpenSSL::Crypto)
add_test(NAME Schema2ResourceInstallFixtureTest COMMAND Schema2ResourceInstallFixtureTest)
