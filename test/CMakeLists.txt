cmake_minimum_required(VERSION 3.16)
project(crosspoint_reader_tests C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
)

set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)
# Keep host tests independent from a prior PlatformIO install while using the
# same ArduinoJson release as the firmware profile.
FetchContent_Declare(
  arduinojson
  GIT_REPOSITORY https://github.com/bblanchon/ArduinoJson.git
  GIT_TAG v7.4.2
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(arduinojson)
set(ARDUINOJSON_INCLUDE_DIR "${arduinojson_SOURCE_DIR}/src")

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
# Generate ignored i18n headers in the build tree for clean host checkouts.
# The firmware pre-build hook generates the same headers in lib/I18n.
find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(I18N_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated/i18n")
file(MAKE_DIRECTORY "${I18N_GENERATED_DIR}")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${REPO_ROOT}/scripts/gen_i18n.py"
          "${REPO_ROOT}/lib/I18n/translations" "${I18N_GENERATED_DIR}"
          --src-dirs "${REPO_ROOT}/src" "${REPO_ROOT}/lib"
          --strip-unused --builtin-langs en
  WORKING_DIRECTORY "${REPO_ROOT}"
  RESULT_VARIABLE I18N_GENERATOR_RESULT
  OUTPUT_VARIABLE I18N_GENERATOR_OUTPUT
  ERROR_VARIABLE I18N_GENERATOR_ERROR
)
if(NOT I18N_GENERATOR_RESULT EQUAL 0)
  message(FATAL_ERROR
    "Could not generate host i18n headers: ${I18N_GENERATOR_ERROR}${I18N_GENERATOR_OUTPUT}")
endif()

add_library(crosspoint_test_common INTERFACE)
target_include_directories(crosspoint_test_common INTERFACE
  ${REPO_ROOT}
  ${REPO_ROOT}/lib
  ${REPO_ROOT}/src
  ${I18N_GENERATED_DIR}
)
if(MSVC)
  target_compile_options(crosspoint_test_common INTERFACE /W4)
else()
  target_compile_options(crosspoint_test_common INTERFACE
    -Wall
    -Wextra
    -pedantic
  )
endif()

enable_testing()
include(GoogleTest)

add_subdirectory(streaming_json_parser)
add_subdirectory(release_json_parser)
add_subdirectory(differential_rounding)
add_subdirectory(hyphenation_eval)
add_subdirectory(utf8_compose)
add_subdirectory(opds_filename)
add_subdirectory(opds_torture)
add_subdirectory(epub_parser)
add_subdirectory(epub_inflate_scratch)
add_subdirectory(library_book_preparation)
add_subdirectory(library_sort)
add_subdirectory(css_typography)
add_subdirectory(css_cascade)
add_subdirectory(minibidi_arabic)
add_subdirectory(arabic_foundation)
add_subdirectory(combining_marks)
add_subdirectory(gfx_line_clipping)
add_subdirectory(gfx_bitmap_scaling)
add_subdirectory(gfx_space_advance)
add_subdirectory(carousel_geometry)
add_subdirectory(ligature_guard)
add_subdirectory(dictionary_sources)
add_subdirectory(spine_shelf)
add_subdirectory(book_format)
add_subdirectory(statistics_date)
add_subdirectory(keyboard_utf8_boundaries)
add_subdirectory(font_selection_compatibility)
add_subdirectory(section_cache)
add_subdirectory(epub_page_turn_queue)
add_subdirectory(epub_png_header)
add_subdirectory(quick_actions)
add_subdirectory(status_progress)
add_subdirectory(ble_memory_policy)
add_subdirectory(transient_notification_policy)
add_subdirectory(reader_touch_policy)
add_subdirectory(ble_session_lifecycle)
add_subdirectory(xtc_render_memory)
add_subdirectory(xtc_thumbnail_stream)
add_subdirectory(xtc_metadata)
add_subdirectory(koreader_sync_pages)
add_subdirectory(ble_input_mapping)
add_subdirectory(home_snapshot_policy)
add_subdirectory(home_theme_policy)
add_subdirectory(folio_lite_layout)
add_subdirectory(thumbnail_miss_memo)
add_subdirectory(book_rating_geometry)
add_subdirectory(sleep_composer)
add_subdirectory(random_sleep_pool)
add_subdirectory(web_clippings_api)
add_subdirectory(clippings)
add_subdirectory(web_stability)
add_subdirectory(settings_persistence)
add_subdirectory(ui_dark_mode_policy)
add_subdirectory(recent_books_store)
add_subdirectory(book_state_store)
add_subdirectory(reader_personalization)
add_subdirectory(epub_publisher_font_catalog)
add_subdirectory(reader_word_spacing)
add_subdirectory(reader_settings_drawer)
add_subdirectory(reader_auto_page_turn)
add_subdirectory(text_darkness)
add_subdirectory(recent_books_view_policy)
add_subdirectory(progress_file)
add_subdirectory(book_cache_utils)
add_subdirectory(sd_advance_table)
add_subdirectory(sd_font_interval_registry)
add_subdirectory(heap_lifetime_trace)

# CrossInk v2.0.0 crash-safe sync state storage (MIT; see licenses/CrossInk-MIT.txt).
add_subdirectory(sync_files)
add_subdirectory(sync_pending)
add_subdirectory(sync_ids)
add_subdirectory(sync_parked)

# CrossInk v2.0.0 portable resource-pack core (MIT; see licenses/CrossInk-MIT.txt).
add_subdirectory(asset_catalog)
add_subdirectory(asset_companion_index)
add_subdirectory(asset_cache_storage)

add_executable(HyphenationPackCoreTest
  hyphenation_pack/HyphenationPackTest.cpp
  ${REPO_ROOT}/lib/HyphenationPack/Crc32.cpp
  ${REPO_ROOT}/lib/HyphenationPack/HyphenationPack.cpp)
target_include_directories(HyphenationPackCoreTest PRIVATE
  ${REPO_ROOT}/lib/HyphenationPack
  ${REPO_ROOT}/lib/Memory)
target_compile_features(HyphenationPackCoreTest PRIVATE cxx_std_20)
target_compile_options(HyphenationPackCoreTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME HyphenationPackCoreTest COMMAND HyphenationPackCoreTest)

add_executable(LanguageCacheCoreTest
  language_cache/LanguageCacheTest.cpp
  ${REPO_ROOT}/lib/LanguageCache/LanguageCache.cpp)
target_include_directories(LanguageCacheCoreTest PRIVATE
  ${REPO_ROOT}/lib/LanguageCache
  ${REPO_ROOT}/lib/Memory)
target_compile_features(LanguageCacheCoreTest PRIVATE cxx_std_20)
target_compile_options(LanguageCacheCoreTest PRIVATE -Wall -Wextra -Werror)
add_test(NAME LanguageCacheCoreTest COMMAND LanguageCacheCoreTest)
