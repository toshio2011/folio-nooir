# X4 Classic Reader settings and simulator restart — 2026-12-03

## Result

Classic SDL2 host Actions run `47070072678` passed on source `42ed80172d5d736803dea9d18a1f416665b57bcd`. The test uses Classic button events and the existing Reader settings contract; no firmware functionality or input behavior was changed.

The runner opens the generated EPUB from Home/Library, turns a page, enters Reader Menu, selects Reader Options, and uses the Size tab to change the default 14 pt font to 16 pt. It verifies that the selected row screenshot changed, the Reader page after reflow differs, the saved setting is `fontSize: 2`, and an EPUB progress record was written. It exits Reader, starts a new SDL2 process against the same folder-backed SD and verifies that the last EPUB reopens. The saved and loaded cache location match at spine 1/page 0. It re-enters Text Settings and verifies that the selected 16 pt UI screenshot is byte-identical to the pre-restart selected screenshot.

Actions run `47070072678` also passed the Classic SDL2 build and button/menu smoke, the five-format EPUB/TXT/XTC/XTCH/CBZ Reader page-turn/exit/reopen suite, and CTest 732/732. The report, build/test logs and screenshots are in private LFS archive commit `1ddd16c28bb98fc9a32c928be0c79dd2f80668a0`, payload `folio-nooir/s3/validation/2026-12-03-actions-47070072678/evidence.zip` (397,856 bytes, SHA-256 `e456d5bbd81f1b9cf1dd36a17c502e758425d73fc7f1fd7d918e697fdcfaf4e6`). A clean clone verified the outer sidecar, ZIP integrity and embedded SHA-256 manifest.

## Input schedule finding

The first attempt, run `47068797220`, successfully reached Text Settings and persisted the new size, but the second process stopped after opening Reader Menu. Its schedule lacked the Down/Confirm pair needed to select Reader Options. The runner was corrected to reopen the book first, then enter Reader Menu, navigate into Reader Options, and capture the selected size after restart. The corrected run passed. This was a test-input schedule omission, not a production firmware defect.

## Evidence boundary and follow-up

This is native SDL2 host simulation with folder-backed storage. It is not ESP32-S3 firmware QEMU and does not establish physical button feel, SDMMC durability, panel refresh, touch, or tilt behavior. The result does not validate CFF, publisher fonts, per-book font settings, or physical typography. Next: add Classic CFF/TTF UI rendering cases and continue testing font ownership across Reader entry/exit and sleep/USB transitions without changing shared C3-owned settings models.
