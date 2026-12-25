set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(FREEINK_FONT_ROOT "${REPO_ROOT}/freeink-sdk-s3/libs/font/FreeInkFont")
file(GLOB FREETYPE_SOURCES CONFIGURE_DEPENDS "${FREEINK_FONT_ROOT}/src/freetype/*.c")

add_executable(S3NativeFontSourceTest
  S3NativeFontSourceTest.cpp
  MockS3FontRuntime.cpp
  ${REPO_ROOT}/src/util/S3NativeFontFamily.cpp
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
target_link_libraries(S3NativeFontSourceTest PRIVATE crosspoint_test_common GTest::gtest_main)
target_include_directories(S3NativeFontSourceTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
  ${REPO_ROOT}/src/util
  ${REPO_ROOT}/lib/EpdFont
  ${FREEINK_FONT_ROOT}/include
  ${FREEINK_FONT_ROOT}/src
  ${FREEINK_FONT_ROOT}/third_party/stb
  ${FREEINK_FONT_ROOT}/third_party/freetype/include
  ${REPO_ROOT}/lib/Utf8
)
target_compile_definitions(S3NativeFontSourceTest PRIVATE
  FREEINK_CAP_NATIVE_FONTS=1
  FREEINK_FONT_ENABLE_CFF=1
  FREEINK_FONT_ENABLE_AUTOHINT=1
  FREEINK_FONT_ENABLE_NATIVE_HINTING=1
  FREEINK_FONT_ENABLE_MONOCHROME=1
  S3_NATIVE_FONT_TTF_FIXTURE="${FREEINK_FONT_ROOT}/../..//book/FreeInkBook/test/fixtures/fonts/DejaVuSans.ttf"
  S3_NATIVE_FONT_NOTO_SERIF_DIR="${REPO_ROOT}/lib/EpdFont/builtinFonts/source/NotoSerif"
  S3_NATIVE_FONT_OPENDYSLEXIC_DIR="${REPO_ROOT}/lib/EpdFont/builtinFonts/source/OpenDyslexic"
  S3_NATIVE_FONT_LEXEND_DECA_DIR="${REPO_ROOT}/resources/fonts/native/LexendDeca"
  S3_NATIVE_FONT_BITTER_DIR="${REPO_ROOT}/resources/fonts/native/Bitter"
  S3_NATIVE_FONT_EXTERNAL_NOTO_SERIF_DIR="${REPO_ROOT}/resources/fonts/native/NotoSerif"
)
set_target_properties(S3NativeFontSourceTest PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
gtest_discover_tests(S3NativeFontSourceTest)
