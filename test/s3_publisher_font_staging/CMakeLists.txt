set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(FREEINK_FONT_ROOT "${REPO_ROOT}/freeink-sdk-s3/libs/font/FreeInkFont")
file(GLOB FREETYPE_SOURCES CONFIGURE_DEPENDS "${FREEINK_FONT_ROOT}/src/freetype/*.c")

add_executable(S3PublisherFontStagingTest
  S3PublisherFontStagingTest.cpp
  ${REPO_ROOT}/test/s3_native_font_source/MockS3FontRuntime.cpp
  ${REPO_ROOT}/src/util/S3PublisherFontStaging.cpp
  ${REPO_ROOT}/src/util/S3NativeFontFamily.cpp
  ${REPO_ROOT}/src/util/S3BuiltinFontSource.cpp
  ${REPO_ROOT}/lib/EpdFont/builtinFonts/S3BuiltinFontData.generated.cpp
  ${REPO_ROOT}/lib/EpdFont/FreeInkRasterEpdAdapter.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFont.cpp
  ${REPO_ROOT}/lib/EpdFont/EpdFontFamily.cpp
  ${REPO_ROOT}/lib/Utf8/Utf8.cpp
  ${FREEINK_FONT_ROOT}/src/FtFont.cpp
  ${FREEINK_FONT_ROOT}/src/TtfFont.cpp
  ${FREEINK_FONT_ROOT}/src/Gpos.cpp
  ${FREEINK_FONT_ROOT}/src/Gsub.cpp
  ${FREEINK_FONT_ROOT}/src/FontAlloc.c
  ${FREETYPE_SOURCES}
)
target_link_libraries(S3PublisherFontStagingTest PRIVATE crosspoint_test_common GTest::gtest_main)
target_include_directories(S3PublisherFontStagingTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/test/s3_native_font_source
  ${REPO_ROOT}/src/util
  ${REPO_ROOT}/lib/EpdFont
  ${FREEINK_FONT_ROOT}/include
  ${FREEINK_FONT_ROOT}/src
  ${FREEINK_FONT_ROOT}/third_party/stb
  ${FREEINK_FONT_ROOT}/third_party/freetype/include
  ${REPO_ROOT}/lib/Utf8
)
target_compile_definitions(S3PublisherFontStagingTest PRIVATE
  FREEINK_CAP_NATIVE_FONTS=1
  FREEINK_FONT_ENABLE_CFF=1
  FREEINK_FONT_ENABLE_AUTOHINT=1
  FREEINK_FONT_ENABLE_NATIVE_HINTING=1
  FREEINK_FONT_ENABLE_MONOCHROME=1
  S3_NATIVE_FONT_TTF_FIXTURE="${FREEINK_FONT_ROOT}/../..//book/FreeInkBook/test/fixtures/fonts/DejaVuSans.ttf"
)
set_target_properties(S3PublisherFontStagingTest PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
gtest_discover_tests(S3PublisherFontStagingTest)
