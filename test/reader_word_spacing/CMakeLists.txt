add_executable(reader_word_spacing_test WordSpacingTest.cpp CharacterSpacingTest.cpp)
target_include_directories(reader_word_spacing_test PRIVATE ../../lib/Epub ../../lib/GfxRenderer ../../lib/Utf8)
target_link_libraries(reader_word_spacing_test PRIVATE GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(reader_word_spacing_test)
