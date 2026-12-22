# Nintendo Switch Port & In-Game Tracker Milestones

This document tracks the architectural plan and implemented changes for running **Skyward Sword HD Randomizer** directly on a modded Nintendo Switch (Atmosphère) without relying on a PC.

## Target Architecture

1. **On-Console Seed Generator & Patcher (`.nro`, Title Override Mode)**
   - Runs under Title Override (`R` + launch any game) for full application RAM access.
   - Reuses the existing Python randomizer/patcher (`logic/`, `patches/`, `sslib/`) via `switch-libpython` with statically linked `PyYAML`, `lz4`, and `nlzss11`.
   - Includes a one-time **Auto-Extract** feature using `libnx` (`ncm` / `fs`) + `sdmc:/switch/prod.keys` to extract only the minimal required v1.0.1 files from the installed game directly onto the SD card.
   - Writes LayeredFS output directly to `sdmc:/atmosphere/contents/01002DA013484000/{exefs,romfs}` and exports `tracker_seed.json`.
   - Built via GitHub Actions in a `devkitpro/devkita64` container.

2. **In-Game Tracker (`sshd-tracker.ovl`, Ultrahand Overlay)**
   - Native `libultrahand` overlay (`sdmc:/switch/.overlays/sshd-tracker.ovl`) loaded by `nx-ovlloader`.
   - Reads `tracker_seed.json` (no heavy YAML parsing or full logic solver in overlay RAM).
   - Evaluates pre-flattened `Requirement` ASTs (`AND`/`OR`/`ITEM`/`COUNT`/`WALLET_CAPACITY`/`GRATITUDE_CRYSTALS`/`TRACKER_NOTE`) to show in-logic vs. out-of-logic checks.
   - Uses Atmosphère's `dmnt:cht` service to read live `FILE_MGR.FA` and active `FlagMgr` memory only while the overlay is open (zero in-game FPS impact), with manual toggle fallback.
   - Built via GitHub Actions in a `devkitpro/devkita64` container.

---

## Milestone 1 — Headless Prep, Minimal Extract, & Tracker Export (`Completed`)

### Changes Implemented

1. **Decoupled `PySide6` & Desktop-Only Dependencies from Headless/Switch Runs**
   - `gui/dialogs/dialog_header.py`: Moved `gui.guithreads` imports inside `if not args.nogui:` with a `ModuleNotFoundError` fallback so headless CLI runs and unit tests work without `PySide6`.
   - `sslib/u8file.py`: Made `nlzss11` imports lazy inside `get_parsed_U8_from_path()` and `build_and_compress_U8()`.
   - `filepathconstants.py`: Added `SSHD_USERDATA_DIR` environment override, `sys.platform == "horizon"` default (`sdmc:/switch/sshd-rando`), and a fallback if `platformdirs` is not installed on macOS.
   - `util/arguments.py`: Added `--config`, `--output`, `--minimal-extract`, and `--export-tracker` CLI flags, and enabled `parse_known_args()` when running under `unittest` or `pytest`.

2. **Minimal Extract Verification Mode**
   - `randomizer/verify_extract.py`: Added `get_required_extract_hashes()` and `minimal` / `language_id` parameters to `verify_extract()`.
   - Minimal mode verifies only the files actually read by `AllPatchHandler` for the chosen language (12 hashed files: `exefs/{main, subsdk1, sdk}`, `romfs/Layout/{EndRoll.arc, Title2D.arc}`, `romfs/Object/NX/ObjectPack.arc.LZ`, and the 6 `<lang>/*.arc` event files, plus checking that `romfs/Stage/` exists) while preserving v1.0.0 rejection.

3. **Compact Tracker Bundle Exporter (`tracker_seed.json`)**
   - `randomizer/tracker_export.py`: Added `build_tracker_bundle()` and `export_tracker_bundle()` (`schema_version: 1`).
   - Exports:
     - `meta`: `seed`, `hash`, `setting_string`, `language`, `required_dungeons`, `empty_unrequired_dungeons`, `spoiler_included`, and `symbols_v101` (relative offsets from `main` NSO base for `FILE_MGR`, `STORYFLAG_MGR`, `ITEMFLAG_MGR`, `SCENEFLAG_MGR`, `DUNGEONFLAG_MGR`, `CURRENT_STAGE_NAME`, and `SaveFile` flag arrays).
     - `items`: trackable items, starting counts, and RAM flag mappings (`itemflags`, `storyflags`, `dungeonflag`, `counter`).
     - `areas`, `locations`, and `entrances`: mapped to `data/tracker_areas.yaml`, including serialized `loc.computed_requirement` ASTs, human-readable `requirement_text`, `patch_paths`, and deterministic `custom_flag` assignments. Spoilers (`spoiler_item`, `replaces`) are omitted when `generate_spoiler_log` is `False`.
   - `randomizer/randomize.py`: Wired `--config`, `--output`, `--minimal-extract`, and `--export-tracker` (auto-exporting `<output_dir>/tracker_seed.json` on full runs).

4. **Tests Added**
   - `tests/test_milestone1.py`: Unit tests covering minimal extract hash subsets, minimal `verify_extract` pass/v1.0.0 rejection, and `tracker_seed.json` export with spoilers enabled/disabled.

---

## Milestone 2 — Ultrahand Overlay Tracker & Switch CI (`Completed`)

### Changes Implemented

1. **Zero-Exception C++23 Tracker Core (`switch_overlay/`)**
   - `switch_overlay/include/json_lite.hpp`, `switch_overlay/source/json_lite.cpp`: Self-contained zero-exception JSON parser compatible with `-fno-exceptions -fno-rtti` (avoids symbol collisions with `libultrahand`'s bundled `cJSON`).
   - `switch_overlay/include/tracker_model.hpp`, `switch_overlay/source/tracker_model.cpp`: Loads `tracker_seed.json`, evaluates pre-flattened `Requirement` ASTs (`AND`, `OR`, `ITEM`, `WALLET_CAPACITY`, `GRATITUDE_CRYSTALS`, `TRACKER_NOTE`), computes per-area `(in_logic / unchecked / total)` counts, and persists manual toggles to `sdmc:/switch/sshd-rando/tracker_state.txt`.
   - `switch_overlay/include/ram_tracker.hpp`, `switch_overlay/source/ram_tracker.cpp`: Decodes `FILE_MGR.FA` + live uncommitted `FlagSpace` arrays (`STORYFLAG_MGR`, `ITEMFLAG_MGR`, `SCENEFLAG_MGR`) using SSHD v1.0.1 `FlagDefinition` tables (probing `STORYFLAG_MGR` for `storyflag_definitions` at `main + 0x164DBD0` to auto-discover `ITEMFLAG_MGR`'s table offset), dungeonflags (Map/Boss Key/total Small Keys), and custom-flag locations.

2. **Atmosphère `dmnt:cht` IPC Client**
   - `switch_overlay/include/dmntcht.h`, `switch_overlay/source/dmntcht.c`: Implements `dmntchtHasCheatProcess` (`65000`), `dmntchtGetCheatProcessMetadata` (`65002`), `dmntchtForceOpenCheatProcess` (`65003`), and `dmntchtReadCheatProcessMemory` (`65102`).

3. **`libultrahand` Overlay UI & Build System**
   - `switch_overlay/source/main.cpp`: Controller-first overlay (`MainMenuGui`, `AreasGui`, `LocationsGui`, `LocationDetailGui`, `InventoryGui`, `InfoListGui` for required dungeons and shuffled entrances). Polls `dmnt:cht` only while visible (~30-frame interval) with manual toggle fallback.
   - `switch_overlay/Makefile`, `switch_overlay/Makefile.build`: Standard `libnx` + `libultrahand` (`ultrahand.mk`) build appending the mandatory `ULTR` footer to produce `sshd-tracker.ovl`.

4. **Bug Fixes Found by Host C++ Verification**
   - `randomizer/tracker_export.py`: Fixed `excluded` flag to check only `loc.name in world.setting_map.excluded_locations` (removed `loc.is_gui_excluded_location`, which erroneously hid most progression checks) and added `storyflag_definitions: 0x164DBD0` to `MAIN_SYMBOLS_V101`.
   - `switch_overlay/source/ram_tracker.cpp`, `switch_overlay/source/main.cpp`: Fixed `"Goddess Harp"` -> `"Goddess's Harp"` to match `constants/itemnames.py`.
   - `switch_overlay/include/ram_tracker.hpp`, `switch_overlay/source/ram_tracker.cpp`: Guarded Switch-only fields/constants with `#ifdef __SWITCH__` so `-Wall -Wextra -Werror` builds cleanly on both host and Switch.

5. **Tests & GitHub Actions CI**
   - `switch_overlay/tests/test_tracker.cpp`: Host C++23 unit tests parsing a real exported `tracker_seed.json`, verifying area/logic counts, wallet & crystal math, manual persistence, and `decode_ram_buffers()` for storyflags, live `FlagSpace` overrides, dungeonflags, small keys, and custom sceneflags.
   - `.github/workflows/switch.yaml`: Runs `test-overlay-logic` (exports `tracker_seed.json` and runs `test_tracker`) and `build-overlay` (builds `sshd-tracker.ovl` in `devkitpro/devkita64:latest` with `ppkantorski/libultrahand`).

---

## Milestone 3 — Switch `.nro` Generator, Auto-Extractor, & Patcher (`Scaffolded & Core Verified`)

### Changes Implemented

1. **Switch `.nro` Project & Build System (`switch_app/`)**
   - `switch_app/Makefile`, `switch_app/Makefile.build`: `libnx` `.nro` build with optional `WITH_SWITCH_PYTHON=1` flag for linking `switch-libpython` (`-lpython3.12 -lm -lz -lnx`).

2. **Config, Preset, & Minimal Extract Manager**
   - `switch_app/include/app_config.hpp`, `switch_app/source/app_config.cpp`: Manages `sdmc:/switch/sshd-rando/` paths, discovers YAML presets, reads/updates `seed`, `language`, and `generate_spoiler_log` in `config.yaml`, generates random seeds, and checks minimal `sshd_extract` completeness for the selected language.

3. **Auto-Extract Prerequisites, Filter, & `ncm` Scanner**
   - `switch_app/include/auto_extract.hpp`, `switch_app/source/auto_extract.cpp`: Implements `is_extract_file_needed()` (minimal `exefs/{main, subsdk1, sdk}`, `Layout/`, `ObjectPack.arc.LZ`, `Stage/`, and chosen language event arcs), Lockpick_RCM `prod.keys` parser (`parse_prod_keys` / `load_prod_keys_file`), and Switch `ncm` scanner checking SD/eMMC for base (`01002DA013484000`) and v1.0.1 update (`01002DA013484800`).
   - *Follow-up integration:* Link an NCA/BKTR/RomFS decryption backend (e.g., from `nxdumptool`, GPLv3) at the marked hook point in `run_auto_extract()`.

4. **Embedded Python Runner & Controller UI**
   - `switch_app/include/python_runner.hpp`, `switch_app/source/python_runner.cpp`: Builds the headless CLI invocation (`sshdrando.py --nogui --minimal-extract --config ... --output sdmc:/atmosphere/contents/01002DA013484000 --export-tracker sdmc:/switch/sshd-rando/tracker_seed.json`) and invokes embedded CPython when built with `WITH_SWITCH_PYTHON=1`.
   - `switch_app/source/main.cpp`: Controller-friendly `libnx` console UI with Applet vs. Title Override (`appletGetAppletType()`) warning, preset selector, random seed generator, spoiler toggle, language switcher, Auto-Extract trigger, and Generate & Patch trigger.
   - *Follow-up integration:* Build `switch-libpython` + cross-compiled `PyYAML`, `lz4`, and `nlzss11` portlibs in CI and enable `WITH_SWITCH_PYTHON=1`.

5. **SD Card Bundle Packager & Embedded Python Build Script**
   - `switch_app/scripts/prepare_switch_bundle.py`: Stages only the minimal headless Python runtime files (`sshdrando.py`, `filepathconstants.py`, `constants/`, `data/`, `logic/`, `patches/`, `randomizer/`, `sslib/`, `util/`, `gui/dialogs/dialog_header.py`, `asm/*/diffs/`, required `assets/`) into `switch/sshd-rando/app/` and creates expected SD folders + zip archive.
   - `switch_app/scripts/build_python_extensions.sh`: Automates fetching/building `nx-python/switch-libpython` and staging pure-Python `PyYAML` inside `devkitpro/devkita64:latest` (with instructions for static `lz4` / `nlzss11` extensions).
   - `switch_app/include/nca_extractor.hpp`, `switch_app/source/nca_extractor.cpp`: Typed `NcaExtractCallbacks` / `extract_sshd_minimal_with_backend()` adapter wired into `run_auto_extract()` (gated behind `WITH_NXDT=1`) plus `filter_extract_candidates()` helper.

6. **Tests & GitHub Actions CI**
   - `switch_app/tests/test_app_core.cpp`: Host C++23 unit tests covering `is_extract_file_needed`, `parse_prod_keys`, `AppConfig` read/write & preset discovery, `has_minimal_extract`, `build_runner_argv`, `filter_extract_candidates`, and backend status.
   - `tests/test_switch_bundle.py`: Verifies `prepare_switch_bundle.py` excludes bloat and executes `sshdrando.py --nogui --dryrun --export-tracker` directly from the isolated staged SD bundle.
   - `.github/workflows/switch.yaml`: Runs `test-overlay-logic`, `test-app-core` (including `bash -n` and `test_switch_bundle.py`), `build-overlay` (`sshd-tracker.ovl`), `build-app` (`sshd-rando.nro`), and `package-sd-bundle` (`sshd-rando-switch-bundle.zip`).
