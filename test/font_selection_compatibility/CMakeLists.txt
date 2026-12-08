add_executable(font_selection_compatibility_test FontSelectionCompatibilityTest.cpp SdCardFontRegistryHost.cpp
               ../../lib/EpdFont/SdCardFontRegistry.cpp
               ../../lib/EpdFont/EpdFontFamily.cpp ../../lib/EpdFont/EpdFont.cpp ../../lib/Utf8/Utf8.cpp)
target_include_directories(font_selection_compatibility_test PRIVATE
                           ${CMAKE_CURRENT_SOURCE_DIR}/stubs
                           ${CMAKE_SOURCE_DIR}/../lib/EpdFont
                           ${CMAKE_SOURCE_DIR}/../lib/GfxRenderer
                           ${CMAKE_SOURCE_DIR}/../lib/Utf8
                           ${CMAKE_SOURCE_DIR}/../lib/hal
                           ${CMAKE_SOURCE_DIR}/../lib/Logging\n                           ${CMAKE_SOURCE_DIR}/../src)
target_link_libraries(font_selection_compatibility_test PRIVATE GTest::gtest_main crosspoint_test_common)
target_compile_definitions(font_selection_compatibility_test PRIVATE FREEINK_CAP_NATIVE_FONTS=1)

gtest_discover_tests(font_selection_compatibility_test)
