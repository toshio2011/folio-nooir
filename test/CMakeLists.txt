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

# Generate the same offline packs that the Reader's local manager consumes.
# Keep them in the build tree so tests never add release assets to the source.
set(HYPHENATION_PACKS_DIR "${CMAKE_BINARY_DIR}/generated/hyphenation")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${REPO_ROOT}/scripts/package_hyphenation.py"
          --output-dir "${HYPHENATION_PACKS_DIR}" --version "host-test"
  WORKING_DIRECTORY "${REPO_ROOT}"
  RESULT_VARIABLE HYPHENATION_PACKAGER_RESULT
  OUTPUT_VARIABLE HYPHENATION_PACKAGER_OUTPUT
  ERROR_VARIABLE HYPHENATION_PACKAGER_ERROR
)
if(NOT HYPHENATION_PACKAGER_RESULT EQUAL 0)
  message(FATAL_ERROR
    "Could not generate host hyphenation packs: ${HYPHENATION_PACKAGER_ERROR}${HYPHENATION_PACKAGER_OUTPUT}")
endif()

# Generate actual SD language resources for the production C++ LanguageCache
# validator.  These are build-tree fixtures and are never installed in source.
set(LANGUAGE_PACKS_DIR "${CMAKE_BINARY_DIR}/generated/languages")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${REPO_ROOT}/scripts/package_languages.py"
          --version "host-test"
          --output "${CMAKE_BINARY_DIR}/generated/language-packs.zip"
          --pack-dir "${LANGUAGE_PACKS_DIR}"
  WORKING_DIRECTORY "${REPO_ROOT}"
  RESULT_VARIABLE LANGUAGE_PACKAGER_RESULT
  OUTPUT_VARIABLE LANGUAGE_PACKAGER_OUTPUT
  ERROR_VARIABLE LANGUAGE_PACKAGER_ERROR
)
if(NOT LANGUAGE_PACKAGER_RESULT EQUAL 0)
  message(FATAL_ERROR
    "Could not generate host language packs: ${LANGUAGE_PACKAGER_ERROR}${LANGUAGE_PACKAGER_OUTPUT}")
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
add_test(NAME NooirResourcePackGenerationTest
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/resource_packs/package_test.py" "${REPO_ROOT}")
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
add_subdirectory(font_family_transaction)
add_subdirectory(s3_native_font_source)
add_subdirectory(s3_publisher_font_stage)
add_subdirectory(section_cache)
add_subdirectory(epub_page_turn_queue)
add_subdirectory(epub_png_header)
add_subdirectory(quick_actions)
add_subdirectory(status_progress)
add_subdirectory(ble_memory_policy)
add_subdirectory(transient_notification_policy)
add_subdirectory(reader_touch_policy)
add_subdirectory(s3_touch_tap_latch)
add_subdirectory(s3_tilt_retry)
add_subdirectory(firmware_write_policy)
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
add_subdirectory(device_profile)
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
add_subdirectory(sync_progress_changes)
add_subdirectory(nearby_transfer)
add_subdirectory(nearby_sync)

# CrossInk v2.0.0 portable resource-pack core (MIT; see licenses/CrossInk-MIT.txt).
add_subdirectory(asset_catalog)
add_subdirectory(resource_download_pipeline)
add_subdirectory(asset_companion_index)
add_subdirectory(asset_cache_storage)
add_subdirectory(plugin_hub)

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
set(HYPHENATION_GENERATED_PACKS)
foreach(code IN ITEMS de es fi fr it pl ru sv uk)
  list(APPEND HYPHENATION_GENERATED_PACKS
    "${HYPHENATION_PACKS_DIR}/.crossink/hyphenation/hyph-${code}.cphyph")
endforeach()
# Exercise real generated payloads through the same CPHY validator, two-bank
# installer, C3 tail reservation and cache-capacity checks as production.
add_test(NAME HyphenationGeneratedPackValidationTest
  COMMAND HyphenationPackCoreTest --combined-sd-packs ${HYPHENATION_GENERATED_PACKS})

add_executable(LanguageCacheCoreTest
  language_cache/LanguageCacheTest.cpp
  ${REPO_ROOT}/lib/LanguageCache/LanguageCache.cpp)
target_include_directories(LanguageCacheCoreTest PRIVATE
  ${REPO_ROOT}/lib/LanguageCache
  ${REPO_ROOT}/lib/Memory)
target_compile_features(LanguageCacheCoreTest PRIVATE cxx_std_20)
target_compile_options(LanguageCacheCoreTest PRIVATE -Wall -Wextra -Werror)
add_test(NAME LanguageCacheCoreTest COMMAND LanguageCacheCoreTest)

add_executable(LanguagePackValidationTest
  language_cache/LanguagePackValidationTest.cpp
  ${REPO_ROOT}/lib/LanguageCache/LanguageCache.cpp
  ${I18N_GENERATED_DIR}/I18nStrings.cpp)
target_include_directories(LanguagePackValidationTest PRIVATE
  ${REPO_ROOT}/lib/LanguageCache
  ${REPO_ROOT}/lib/Memory
  ${I18N_GENERATED_DIR})
target_compile_features(LanguagePackValidationTest PRIVATE cxx_std_20)
target_compile_options(LanguagePackValidationTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
target_compile_definitions(LanguagePackValidationTest PRIVATE
  NOOIR_LANGUAGE_PACK_DIR="${LANGUAGE_PACKS_DIR}")
add_test(NAME LanguagePackValidationTest COMMAND LanguagePackValidationTest)

add_subdirectory(sync_contract)
add_subdirectory(sync_v1)

add_subdirectory(stardict_package)

# Candidate signer exercises only ephemeral development keys and local package fixtures.
add_test(NAME SignedPluginInventoryPublisherTest
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/plugin_inventory_publisher/test_signing.py")
