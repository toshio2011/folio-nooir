# Picco branch static-analysis triage — 2026-12-03

## Scope and result

The latest fresh generic scan, run `47225543995` at source `e6126b712a1b7cdc1df1d8deda34d9f3ca89bc8a`, reports 705 cppcheck diagnostic events: 1 high, 3 medium, and 701 low. The total and high/medium findings match the prior scans. No cppcheck finding is on a Picco-owned added logic line. The scan remains strict and fails on low, medium, and high findings.

The clang-format-21 check formats the complete C++ tree before checking the diff. The latest run `47225543995` still fails on broad shared-tree differences; the earlier quantified scan `47222436927` produced diffs in 330 files across 1,823 hunks. These are existing shared-branch differences, not a reason to reformat hundreds of unrelated files in the Picco continuation. The two formatting differences introduced by the Picco changes (`HalFrontlight.cpp` log call and the frontlight setting initializer in `SettingsList.h`) were adjusted; the current changed lines in those blocks no longer produce formatter changes. The remaining full-tree check failure needs shared-source owner coordination.

## Classification

| Class | Findings | Triage |
| --- | --- | --- |
| Picco-specific | 0 cppcheck findings on Picco-owned changed logic | No Picco-owned high/medium issue was identified. The Picco artifact path and copy guard are covered by focused Python tests. |
| Newly introduced shared-code | 0 findings on the current Picco delta | Previous changed-line comparison also found no cppcheck diagnostics on the application changes that entered the Picco branch. |
| Pre-existing shared-code | 3 medium diagnostics; 701 low diagnostic events | See actionable items and repeated low-level families below. These are inherited application/renderer findings, not Picco hardware-adapter defects. |
| Confirmed false positive | 1 high diagnostic | `SleepActivity.cpp:387 [objectIndex]` is a cppcheck model false positive for PNGdec's palette pointer; bounds are within the 1,024-byte palette/alpha buffer. Details below. |

### High: palette indexing false positive

`src/activities/boot_sleep/SleepActivity.cpp:387` warns that `pPalette` is a local variable accessed at a non-zero index. The pinned PNGdec API declares `PNGDRAW::pPalette` as `uint8_t*`; it points into the decoder-owned `ucPalette[1024]` buffer. The RGB triplet offsets for an 8-bit index are `index * 3` through `index * 3 + 2` (maximum 767), and alpha is at offset `768 + index` (maximum 1023). This is valid pointer indexing, not indexing a one-element local array. The code is unchanged shared source. No suppression was added.

### Medium: owner review

- `src/activities/ActivityManager.cpp:272` and `:299` (`identicalInnerCondition`): duplicate nested notification guards occur in two related branches. Review whether the outer and inner conditions intentionally describe different notification sources for BLE-enabled builds. If so, clarify the predicates; if not, simplify the logic with BLE-on/off regression coverage. These lines are unchanged shared source.
- `src/activities/settings/SettingsActivity.cpp:156` (`identicalConditionAfterEarlyExit`): the `section == selectedSectionIndex` check is reached after the same condition has already returned. Review the intended expanded-section row accounting and replace it with the relevant loaded/selected section comparison if appropriate. Add a focused settings-row test before changing behavior. This is unchanged shared source.

### Low: repeated shared families

The 701 events collapse to about 110 unique `(file, line, diagnostic)` locations; templates cause repeated reports. Most are renderer style/performance suggestions: `arithOperationsOnVoidPointer` (375 events at five locations in `BitmapHelpers.h`), `useStlAlgorithm` (177), and `passedByValue` (74). The rest include unused variables, always-true configuration-dependent conditions, scope/const suggestions, and shadowing. The S3/shared application owner can prioritize these by actual runtime and API impact; do not apply blanket suppressions or style-only rewrites to the Picco branch.

## Reproduction and workflow notes

- Generic run `47221173831` at `7ef7ec9` reported the same cppcheck totals. It also exposed a host-test failure: `I18nKeys.h` is generated and ignored, while `pio pkg install -e default` installs dependencies but does not run the PlatformIO pre-build generator.
- The host-test workflow now explicitly runs `python scripts/gen_i18n.py` before CMake. Fresh generic run `47222436927` at `ee227a06` verified the localization fix and passed the host build plus 734 CTest cases; the later complete generic result is run `47225543995` at `e6126b71` and is recorded in `VALIDATION_2026-12-03.md`.
- In the same run, each `default`/`sticky` post-build callback was invoked twice; the second byte-identical copy hit the strict overwrite guard. The branch now treats an identical repeat as a no-op only when the opt-in profile directory is set, while changed bytes and legacy/exact output collisions still fail. Focused artifact tests pass 10/10; generic Actions run `47225543995` subsequently passed default/sticky builds and artifact upload, with duplicate identical callbacks safely ignored only in opt-in profile-output mode.
- Preserve the cppcheck and clang-format gates. No diagnostics are suppressed and no repository-wide formatting change is proposed here.
