"""Package the minimal self-contained Python runtime files for Switch SD card."""

from __future__ import annotations

import argparse
import shutil
import zipfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]

# Top-level Python files needed by sshdrando.py --nogui
ROOT_FILES = (
    "sshdrando.py",
    "filepathconstants.py",
)

# Directories copied wholesale (excluding __pycache__)
COPY_DIRS = (
    "constants",
    "data",
    "logic",
    "patches",
    "randomizer",
    "sslib",
    "util",
)

# Minimal subset of gui/ needed by headless progress hooks
GUI_FILES = (
    "gui/dialogs/dialog_header.py",
)

# Minimal assets needed for patching (skip tracker PNGs / fonts)
ASSET_FILES = (
    "assets/BZS_Template.arc",
    "assets/sshdr-logo.tpl",
    "assets/th_rogo_03.tpl",
    "assets/th_rogo_04.tpl",
)
ASSET_DIRS = (
    "assets/tablets",
)

# Pre-assembled ASM/Rust binary diffs (no devkitA64/cargo needed on Switch)
ASM_DIFF_DIRS = (
    "asm/patches/diffs",
    "asm/additions/diffs",
    "asm/sdk/diffs",
)


def _ignore_pycache(_dir: str, names: list[str]) -> set[str]:
    return {n for n in names if n == "__pycache__" or n.endswith(".pyc")}


def _copy_file(src: Path, dest_root: Path, rel: str) -> None:
    if not src.is_file():
        raise FileNotFoundError(f"Required Switch bundle file missing: {src}")
    target = dest_root / rel
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, target)


def stage_switch_app_files(output_dir: Path, repo_root: Path = REPO_ROOT) -> Path:
    """Copy minimal headless randomizer files into `<output_dir>/switch/sshd-rando/app`."""
    app_dir = output_dir / "switch" / "sshd-rando" / "app"
    if app_dir.exists():
        shutil.rmtree(app_dir)
    app_dir.mkdir(parents=True, exist_ok=True)

    for rel in ROOT_FILES:
        _copy_file(repo_root / rel, app_dir, rel)

    for rel in COPY_DIRS:
        src = repo_root / rel
        if not src.is_dir():
            raise FileNotFoundError(f"Required directory missing: {src}")
        shutil.copytree(src, app_dir / rel, ignore=_ignore_pycache)

    for rel in GUI_FILES:
        _copy_file(repo_root / rel, app_dir, rel)

    for rel in ASSET_FILES:
        src = repo_root / rel
        if src.is_file():
            _copy_file(src, app_dir, rel)

    for rel in ASSET_DIRS:
        src = repo_root / rel
        if src.is_dir():
            shutil.copytree(src, app_dir / rel, ignore=_ignore_pycache)

    for rel in ASM_DIFF_DIRS:
        src = repo_root / rel
        if src.is_dir():
            shutil.copytree(src, app_dir / rel, ignore=_ignore_pycache)

    # Create expected runtime folders on SD card
    for sub in ("sshd_extract", "presets", "plandomizers", "cache", "logs"):
        (output_dir / "switch" / "sshd-rando" / sub).mkdir(parents=True, exist_ok=True)
    (output_dir / "switch" / ".overlays").mkdir(parents=True, exist_ok=True)

    return app_dir


def build_zip(staged_dir: Path, zip_path: Path) -> Path:
    zip_path.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for path in sorted(staged_dir.rglob("*")):
            if path.is_file():
                zf.write(path, path.relative_to(staged_dir).as_posix())
    return zip_path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out",
        type=Path,
        required=True,
        help="Staging output directory (creates switch/sshd-rando/app inside it).",
    )
    parser.add_argument(
        "--zip",
        type=Path,
        default=None,
        help="Optional path to write a zip archive of the staged SD bundle.",
    )
    args = parser.parse_args()

    app_dir = stage_switch_app_files(args.out)
    print(f"Staged Switch app bundle at: {app_dir}")
    if args.zip is not None:
        build_zip(args.out, args.zip)
        print(f"Wrote Switch SD archive to: {args.zip}")


if __name__ == "__main__":
    main()
