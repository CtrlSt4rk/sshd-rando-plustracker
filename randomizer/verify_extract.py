import hashlib
from pathlib import Path
from constants.verificationconstants import *
from filepathconstants import EXEFS_EXTRACT_PATH, ROMFS_EXTRACT_PATH, SSHD_EXTRACT_PATH
from gui.dialogs.dialog_header import (
    print_progress_text,
    print_verify_text,
    update_verify_value,
)


class SSHDExtractError(RuntimeError):
    pass


MINIMAL_EXEFS_FILES = (
    "exefs/main",
    "exefs/subsdk1",
    "exefs/sdk",
)

MINIMAL_ROMFS_FILES = (
    "romfs/Layout/EndRoll.arc",
    "romfs/Layout/Title2D.arc",
    "romfs/Object/NX/ObjectPack.arc.LZ",
)


def get_required_extract_hashes(
    verify_all_files: bool = False,
    minimal: bool = False,
    language_id: str | None = None,
) -> dict[str, str]:
    """Return the map of relative extract paths to expected SHA-256 hashes."""
    if verify_all_files:
        return ALL_FILE_HASHES

    if not minimal:
        return IMPORTANT_FILE_HASHS

    required = {}
    for rel_path in MINIMAL_EXEFS_FILES + MINIMAL_ROMFS_FILES:
        required[rel_path] = IMPORTANT_FILE_HASHS[rel_path]

    if language_id:
        lang_marker = f"/Object/{language_id}/"
        for rel_path, digest in IMPORTANT_FILE_HASHS.items():
            if lang_marker in rel_path:
                required[rel_path] = digest
    else:
        for rel_path, digest in IMPORTANT_FILE_HASHS.items():
            if "/Object/" in rel_path and rel_path.endswith(".arc"):
                required[rel_path] = digest

    return required


def _verify_file_hash(filepath: Path, short_name: str, expected_hash: str) -> None:
    if not filepath.is_file():
        raise SSHDExtractError(
            f"File '{short_name}' is missing. Could not verify extract."
        )

    with open(filepath, "rb") as f:
        digest = hashlib.sha256(f.read()).hexdigest()

    if digest != expected_hash:
        if (
            short_name in BASE_VER_FILE_HASHES
            and digest == BASE_VER_FILE_HASHES[short_name]
        ):
            raise SSHDExtractError(
                f"""
'{short_name}' is from the 1.0.0 version of the game.
Ensure your extract is from the 1.0.1 version of the game.
Could not verify extract.
                        """
            )

        raise SSHDExtractError(
            f"""
Data in file '{short_name}' is incorrect.
Expected sha256 hash of '{expected_hash}' but got '{digest}'.
Could not verify extract.
                    """
        )


def verify_extract(
    verify_all_files: bool = False,
    minimal: bool = False,
    language_id: str | None = None,
):
    print_progress_text("Verifying game extract")
    print_verify_text("Verifying game extract")

    # Verify top level stuff
    if not SSHD_EXTRACT_PATH.is_dir():
        raise SSHDExtractError(
            f"Extract path is not a directory: {SSHD_EXTRACT_PATH}. Could not verify extract."
        )

    extract_dirs = tuple(dirs.name for dirs in SSHD_EXTRACT_PATH.iterdir())

    if "exefs" not in extract_dirs or not EXEFS_EXTRACT_PATH.is_dir():
        raise SSHDExtractError(
            f"Folder 'exefs' not found in extract. Could not verify extract."
        )

    if "romfs" not in extract_dirs or not ROMFS_EXTRACT_PATH.is_dir():
        raise SSHDExtractError(
            f"Folder 'romfs' not found in extract. Could not verify extract."
        )

    if minimal and not (ROMFS_EXTRACT_PATH / "Stage").is_dir():
        raise SSHDExtractError(
            "Folder 'romfs/Stage' not found in extract. Could not verify extract."
        )

    # Verify important files
    if verify_all_files:
        print_progress_text("Verifying all extract files")
        print_verify_text("Verifying all extract files")

    important_file_hashs = get_required_extract_hashes(
        verify_all_files=verify_all_files,
        minimal=minimal,
        language_id=language_id,
    )

    if minimal and not verify_all_files:
        total = max(len(important_file_hashs), 1)
        for index, (short_name, expected_hash) in enumerate(
            important_file_hashs.items()
        ):
            update_verify_value(int((index / total) * 100))
            print_verify_text(f"Verifying {short_name}")
            _verify_file_hash(SSHD_EXTRACT_PATH / short_name, short_name, expected_hash)
            print_verify_text(f"Verified {short_name}")

        update_verify_value(100)
        return

    files_checked = []
    all_files = tuple(SSHD_EXTRACT_PATH.rglob("*"))
    all_files_count = len(all_files)

    for file_index, filepath in enumerate(all_files):
        update_verify_value(int((file_index / all_files_count) * 100))

        if filepath.is_file():
            short_name = filepath.as_posix().split("sshd_extract/")[-1]
            print_verify_text(f"Verifying {short_name}")

            if short_name in important_file_hashs:
                files_checked.append(short_name)
                _verify_file_hash(
                    filepath, short_name, important_file_hashs[short_name]
                )

            print_verify_text(f"Verified {short_name}")

    print_verify_text(f"Verifying all files exist")

    for short_name in important_file_hashs:
        if short_name not in files_checked:
            raise SSHDExtractError(
                f"File '{short_name}' is missing. Could not verify extract."
            )

    update_verify_value(100)
