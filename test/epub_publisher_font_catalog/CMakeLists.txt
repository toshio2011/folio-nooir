add_executable(epub_publisher_font_catalog_test
  EpubPublisherFontCatalogTest.cpp
  EpubPublisherFontChooserTest.cpp
  EpubPublisherFontDiscoveryTest.cpp
  EpubPublisherFontEpubAdapterTest.cpp
  EpubPublisherFontResourceProviderTest.cpp
  EpubPublisherFontRenderCacheTest.cpp
  EpubPublisherFontRenderPlanTest.cpp
  ${REPO_ROOT}/src/util/EpubPublisherFontDiscovery.cpp
  ${REPO_ROOT}/src/util/EpubPublisherFontEpubAdapter.cpp
)
target_include_directories(epub_publisher_font_catalog_test PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}
  ${REPO_ROOT}/lib
  ${REPO_ROOT}/lib/Epub
  ${REPO_ROOT}/src
)
target_link_libraries(epub_publisher_font_catalog_test PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(epub_publisher_font_catalog_test)
