add_executable(ResourceDownloadPipelineTest
  ResourceDownloadPipelineTest.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/AuthenticatedResourceInstall.cpp
  ${REPO_ROOT}/lib/AssetCatalog/AssetCatalog.cpp
  ${REPO_ROOT}/lib/AssetCatalog/ResourcePackageAdapter.cpp
  ${REPO_ROOT}/lib/ResourcePackageBridge/ResourcePackageBridge.cpp
  ${REPO_ROOT}/lib/ResourceTransfer/ResourceDownloadPipeline.cpp
)
target_include_directories(ResourceDownloadPipelineTest PRIVATE
  ${REPO_ROOT}/lib/ResourceTransfer
  ${REPO_ROOT}/lib/ResourcePackageBridge
  ${REPO_ROOT}/lib/AssetCatalog
)
target_link_libraries(ResourceDownloadPipelineTest PRIVATE crosspoint_test_common)
add_test(NAME ResourceDownloadPipelineTest COMMAND ResourceDownloadPipelineTest)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)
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
