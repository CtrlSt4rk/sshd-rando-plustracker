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

## Milestone 2 — Ultrahand Overlay Tracker & Switch CI (`Planned`)

- Scaffold `switch_overlay/` (`libultrahand` C++ `.ovl` project + `Makefile`).
- Implement `tracker_seed.json` loader and C++ `Requirement` AST evaluator.
- Implement `dmnt:cht` IPC reader for `FILE_MGR.FA` + live `FlagSpace` buffers (`STORYFLAG_MGR`, `ITEMFLAG_MGR`, `SCENEFLAG_MGR`, `DUNGEONFLAG_MGR`) with manual toggle fallback.
- Add overlay UI views: Areas, Checks (in-logic / out-of-logic / checked), Inventory, Required Dungeons, and Entrances.
- Add `.github/workflows/switch.yaml` using `devkitpro/devkita64` to build `sshd-tracker.ovl`.

---

## Milestone 3 — Switch `.nro` Generator, Auto-Extractor, & Patcher (`Planned`)

- Scaffold `switch_app/` embedding `switch-libpython` + `PyYAML` + `lz4` + `nlzss11`.
- Implement one-time **Auto-Extract** from installed Skyward Sword HD (`01002DA013484000`) base + v1.0.1 update NCAs using `libnx` (`ncm`/`fs`) + `sdmc:/switch/prod.keys` into minimal `sshd_extract/`.
- Build controller-friendly Switch UI for presets, settings, seed entry, and progress display.
- Write LayeredFS output to `sdmc:/atmosphere/contents/01002DA013484000/` and `tracker_seed.json` for the overlay.
- Extend `.github/workflows/switch.yaml` to build `sshd-rando.nro`.
