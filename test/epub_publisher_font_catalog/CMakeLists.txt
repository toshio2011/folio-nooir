add_executable(epub_publisher_font_catalog_test
  EpubPublisherFontCatalogTest.cpp
  EpubPublisherFontDiscoveryTest.cpp
  EpubPublisherFontResourceProviderTest.cpp
  ${REPO_ROOT}/src/util/EpubPublisherFontDiscovery.cpp
)
target_include_directories(epub_publisher_font_catalog_test PRIVATE
  ${REPO_ROOT}
  ${REPO_ROOT}/src
)
target_link_libraries(epub_publisher_font_catalog_test PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(epub_publisher_font_catalog_test)
