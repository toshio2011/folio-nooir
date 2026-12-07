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


def test_ui_dark_mode_has_a_persisted_display_descriptor() -> None:
    settings_header = (ROOT / "src/CrossPointSettings.h").read_text()
    settings_list = (ROOT / "src/SettingsList.h").read_text()
    activity_manager = (ROOT / "src/activities/ActivityManager.cpp").read_text()
    assert "uint8_t uiDarkMode = 0;" in settings_header
    assert 'SettingInfo::Toggle(StrId::STR_DARK, &CrossPointSettings::uiDarkMode, "uiDarkMode"' in settings_list
    assert "SETTINGS.uiDarkMode != 0" in activity_manager
    assert 'currentActivity->name == "Sleep"' in activity_manager


def test_spine_decoration_finish_and_appearance_are_independent() -> None:
    settings_header = (ROOT / "src/CrossPointSettings.h").read_text()
    settings_list = (ROOT / "src/SettingsList.h").read_text()
    settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
    settings_activity = (ROOT / "src/activities/settings/SettingsActivity.cpp").read_text()
    preview = (ROOT / "src/activities/settings/VisualPreviewActivity.cpp").read_text()
    assert "SPINE_DECORATION_BOOKISH = 3" in settings_header
    assert "SPINE_DECORATION_BALANCED = 0" in settings_header
    assert "SPINE_DECORATION_SUBTLE = 1" in settings_header
    assert "SPINE_DECORATION_EXPRESSIVE = 2" in settings_header
    assert "SPINE_APPEARANCE_ALL_SPINES = 0" in settings_header
    assert "SPINE_APPEARANCE_SPINES_AND_COVERS = 1" in settings_header
    assert "SPINE_APPEARANCE_COVERS_ONLY = 2" in settings_header
    assert "SPINE_FINISH_CLASSIC = 0" in settings_header
    assert "SPINE_FINISH_SHADED = 1" in settings_header
    assert "SPINE_FINISH_ILLUSTRATED = 2" in settings_header
    settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text()
    for stable_value in (
        "SPINE_DECORATION_BALANCED == 0",
        "SPINE_DECORATION_SUBTLE == 1",
        "SPINE_DECORATION_EXPRESSIVE == 2",
        "SPINE_DECORATION_BOOKISH == 3",
        "SPINE_FINISH_CLASSIC == 0",
        "SPINE_FINISH_SHADED == 1",
        "SPINE_FINISH_ILLUSTRATED == 2",
        "SPINE_APPEARANCE_ALL_SPINES == 0",
        "SPINE_APPEARANCE_SPINES_AND_COVERS == 1",
        "SPINE_APPEARANCE_COVERS_ONLY == 2",
    ):
        assert f"static_assert(CrossPointSettings::{stable_value});" in settings_cpp
    assert "uint8_t spineFinish = SPINE_FINISH_CLASSIC;" in settings_header
    assert '"spineFinish", StrId::STR_CAT_DISPLAY' in settings_list
    assert "getPersistedSettingsList()" in function_body(settings_cpp, "void CrossPointSettings::toJson(")
    assert "getPersistedSettingsList()" in function_body(
        settings_cpp, "bool CrossPointSettings::fromJsonForProfile("
    )
    assert "STR_SPINE_FINISH" in settings_activity
    visibility = function_body(settings_activity, "void SettingsActivity::rebuildSettingsLists(")
    assert "liteSpineSetting" in visibility
    assert "SETTINGS.spineFinish =" not in visibility
    assert "PreviewEnumField::SpineFinish" in preview
    assert "SETTINGS.spineFinish" in preview

    base = function_body(settings_list, "inline const std::vector<SettingInfo>& getBaseSettingsList()")
    decoration = base.split('"spineDecorationStyle"', 1)[0].rsplit("SettingInfo::Enum(", 1)[1]
    style = base.split('"spineFinish"', 1)[0].rsplit("SettingInfo::Enum(", 1)[1]
    appearance = base.split('"spineAppearanceMode"', 1)[0].rsplit("SettingInfo::Enum(", 1)[1]
    assert "STR_SPINE_BALANCED" in decoration
    assert "STR_SPINE_SUBTLE" in decoration
    assert "STR_SPINE_EXPRESSIVE" in decoration
    assert "STR_SPINE_BOOKISH" in decoration
    assert "STR_SPINE_CLASSIC" in style
    assert "STR_SPINE_SHADED" in style
    assert "STR_SPINE_ILLUSTRATED" in style
    assert "STR_SPINE_ALL_SPINES" in appearance
    assert "STR_SPINE_SPINES_AND_COVERS" in appearance
    assert "STR_SPINE_COVERS_ONLY" in appearance

    # Spine Finish is always an independent setting. Main exposes it through
    # the shared Visual Preview; Lite exposes it directly in Settings.
    visibility = function_body(settings_activity, "void SettingsActivity::rebuildSettingsLists(")
    assert "liteSpineSetting" in visibility
    assert "setting.nameId == StrId::STR_SPINE_FINISH" in visibility
    assert "SPINE_DECORATION_BOOKISH" not in visibility
    assert "SETTINGS.spineFinish =" not in visibility
    assert "SETTINGS.spineAppearanceMode =" not in visibility
    row_count = function_body(preview, "int VisualPreviewActivity::rowCount() const")
    assert re.search(r"case Tab::Spine:\s*return 6;", row_count)
    activate = function_body(preview, "void VisualPreviewActivity::activateRow(")
    assert "case 3:" in activate and "PreviewEnumField::SpineFinish" in activate
    assert "case 4:" in activate and "PreviewEnumField::SpineAppearance" in activate
    assert "case 5:" in activate and "rerollSeed_" in activate
    assert "spineDecorationPreview_ == CrossPointSettings::SPINE_DECORATION_BOOKISH" not in activate
    assert "spineFinishPreview_ == CrossPointSettings::SPINE_FINISH_ILLUSTRATED" in function_body(
        preview, "void VisualPreviewActivity::renderSpine("
    )

    # The draft-only key from an unpublished local version migrates to the
    # canonical field; released 1.6.7 settings simply use the Classic default.
    migration = function_body(settings_cpp, "bool CrossPointSettings::fromJsonForProfile(")
    assert 'doc["bookishStyle"]' in migration
    assert 'doc["spineFinish"].isNull()' in migration
    assert "needsResave = true;" in migration.split('doc["bookishStyle"]', 1)[1].split("auto clamp", 1)[0]
    assert "SPINE_FINISH_CLASSIC" in migration.split('doc["bookishStyle"]', 1)[1].split("auto clamp", 1)[0]

    commit = function_body(preview, "void VisualPreviewActivity::commitEnumPreview(")
    assert "PreviewEnumField::SpineDecoration" in commit
    assert "setting = &CrossPointSettings::spineDecorationStyle" in commit
    assert "PreviewEnumField::SpineFinish" in commit
    assert "setting = &CrossPointSettings::spineFinish" in commit
    assert "PreviewEnumField::SpineAppearance" in commit
    assert "setting = &CrossPointSettings::spineAppearanceMode" in commit

    matrix = (ROOT / "docs/integration/SPINE_FINISH_REGRESSION_ACCEPTANCE.md").read_text()
    assert re.search(r"36 independent\s+combinations", matrix)
    assert "1.6.7-shaped" in matrix
    assert re.search(r"1, 5, 10, and\s+20 synthetic books", matrix)


if __name__ == "__main__":
    for test in (
        test_settings_serializer_uses_unfiltered_persisted_catalog,
        test_every_capability_filtered_model_field_is_in_the_static_catalog,
        test_device_visibility_is_applied_only_through_the_shared_policy,
        test_ui_dark_mode_has_a_persisted_display_descriptor,
        test_spine_decoration_finish_and_appearance_are_independent,
    ):
        test()
    print("settings persistence schema contract: 5 passed")
