"""Build a semantic-valid settings candidate for Picco font QEMU tests.

The seed is the legacy settings shape accepted by
SettingsPersistenceTest.CompatibleLegacyShapeIsAcceptedForMigration. Keep
the firmware's existing validator authoritative; this helper only mutates a
known-valid document for disposable simulator cards.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any


FIXTURE = (Path(__file__).resolve().parents[1]
           / "test/settings_persistence/fixtures/semantic-valid-reader-settings.json")
REQUIRED_IDENTITIES = (
    ("fontFamily", "fontSize"),
    ("sleepScreen", "sleepTimeout"),
    ("orientation", "fadingFix"),
)


def make_settings(**overrides: Any) -> dict[str, Any]:
    settings = json.loads(FIXTURE.read_text(encoding="utf-8"))
    if not isinstance(settings, dict):
        raise ValueError("semantic-valid settings fixture must be a JSON object")
    for group in REQUIRED_IDENTITIES:
        if not all(isinstance(settings.get(key), int) and not isinstance(settings.get(key), bool)
                   for key in group):
            raise ValueError(f"semantic-valid settings fixture is missing identity fields: {group}")
    settings.update(overrides)
    return settings


def require_semantic_settings_load(log: str) -> None:
    """Fail unless firmware selected and semantically validated the SD JSON."""
    if "settings_source=defaults" in log or "Settings could not be loaded" in log:
        raise RuntimeError("semantic settings load fell back to built-in defaults")
    validation = "settings_candidate=main exists=1 read=1 parse=1 validation=1"
    if validation not in log:
        raise RuntimeError("firmware did not report semantic validation of the staged settings")
