from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]


def function_body(source: str, signature: str) -> str:
    start = source.index(signature)
    opening = source.index("{", start)
    depth = 0
    for index in range(opening, len(source)):
        if source[index] == "{":
            depth += 1
        elif source[index] == "}":
            depth -= 1
            if depth == 0:
                return source[opening + 1 : index]
    raise AssertionError(f"unclosed function: {signature}")


def test_settings_serializer_uses_unfiltered_persisted_catalog() -> None:
    settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
    to_json = function_body(settings_cpp, "void CrossPointSettings::toJson(")
    from_json = function_body(settings_cpp, "bool CrossPointSettings::fromJsonForProfile(")
    assert "getPersistedSettingsList()" in to_json
    assert "getPersistedSettingsList()" in from_json
    assert "getSettingsList()" not in to_json
    assert "getSettingsList()" not in from_json


def test_every_capability_filtered_model_field_is_in_the_static_catalog() -> None:
    settings_list = (ROOT / "src/SettingsList.h").read_text()
    catalog = function_body(settings_list, "inline const std::vector<SettingInfo>& getBaseSettingsList()")
    for key in (
        '"touchReaderControls"',
        '"frontButtonFollowOrientation"',
        '"fadingFix"',
        '"tiltPageTurn"',
    ):
        assert key in catalog, f"missing model descriptor: {key}"
    assert "getPersistedSettingsList() { return getBaseSettingsList(); }" in settings_list


def test_device_visibility_is_applied_only_through_the_shared_policy() -> None:
    settings_list = (ROOT / "src/SettingsList.h").read_text()
    device_ui = (ROOT / "src/activities/settings/SettingsActivity.cpp").read_text()
    web_api = (ROOT / "src/network/CrossPointWebServer.cpp").read_text()
    assert "if (!isSettingControlAvailableOnDevice(base)) continue;" in function_body(
        settings_list, "inline void forEachEffectiveSetting("
    )
    assert "return isSettingControlAvailableOnDevice(setting);" in device_ui
    assert web_api.count("isSettingControlAvailableOnDevice(setting)") >= 3
    assert not re.search(r"BoardConfig::hasTouch\(\).*STR_SUNLIGHT_FADING_FIX", settings_list)


def test_publisher_font_family_is_scoped_to_reader_personalization() -> None:
    settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
    settings_h = (ROOT / "src/CrossPointSettings.h").read_text()
    from_json = function_body(settings_cpp, "bool CrossPointSettings::fromJsonForProfile(")
    personalization = (ROOT / "src/ReaderPersonalizationStore.cpp").read_text()
    reader = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
    assert "uint64_t epubPublisherFontFamilyId = 0;" in settings_h
    assert 'doc["epubPublisherFontFamilyId"] = epubPublisherFontFamilyId;' not in settings_cpp
    assert "Publisher font family identity is persisted per book" in settings_cpp
    assert 'object["epubPublisherFontFamilyId"]' in personalization
    assert "ReaderPersonalizationStore::enterBook(epub->getPath())" in reader
    assert "ReaderPersonalizationStore::leaveBook()" in reader


def test_publisher_font_id_drives_section_layout_and_cache_identity() -> None:
    reader = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text()
    render_spec = function_body(reader, "ReaderRenderSpec EpubReaderActivity::readerRenderSpec(")
    assert "SETTINGS.readerRenderSpec(viewportWidth, viewportHeight)" in render_spec
    assert "spec.fontId = readerFontId();" in render_spec
    assert "readerRenderSpec(buildViewportWidth, buildViewportHeight)" in reader
    assert "readerRenderSpec(viewportWidth, viewportHeight)" in reader
    assert reader.count("SETTINGS.readerRenderSpec(") == 1


if __name__ == "__main__":
    for test in (
        test_settings_serializer_uses_unfiltered_persisted_catalog,
        test_every_capability_filtered_model_field_is_in_the_static_catalog,
        test_device_visibility_is_applied_only_through_the_shared_policy,
        test_publisher_font_family_is_scoped_to_reader_personalization,
        test_publisher_font_id_drives_section_layout_and_cache_identity,
    ):
        test()
    print("settings persistence schema contract: 5 passed")
