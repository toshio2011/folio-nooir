add_executable(FreeInkRasterEpdAdapterTest
  FreeInkRasterEpdAdapterTest.cpp
  ../../lib/EpdFont/FreeInkRasterEpdAdapter.cpp
  ../../lib/EpdFont/EpdFont.cpp
  ../../lib/Utf8/Utf8.cpp
  ../../freeink-sdk-s3/libs/font/FreeInkFont/src/TtfFont.cpp
  ../../freeink-sdk-s3/libs/font/FreeInkFont/src/FontAlloc.c
)
target_link_libraries(FreeInkRasterEpdAdapterTest PRIVATE crosspoint_test_common GTest::gtest_main)
target_include_directories(FreeInkRasterEpdAdapterTest PRIVATE
  ${REPO_ROOT}/freeink-sdk-s3/libs/font/FreeInkFont/include
  ${REPO_ROOT}/freeink-sdk-s3/libs/font/FreeInkFont/third_party/stb
  ${REPO_ROOT}/lib/Utf8
)
target_compile_definitions(FreeInkRasterEpdAdapterTest PRIVATE FREEINK_CAP_NATIVE_FONTS=1)
gtest_discover_tests(FreeInkRasterEpdAdapterTest)
