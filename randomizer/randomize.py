from pathlib import Path

from constants.patchconstants import LANGUAGE_NAME_TO_FILE_ID
from constants.verificationconstants import *
from filepathconstants import CONFIG_PATH
from gui.dialogs.dialog_header import update_progress_value
from logic.config import load_config_from_file
from logic.generate import generate
from patches.allpatchhandler import AllPatchHandler
from randomizer.tracker_export import export_tracker_bundle
from randomizer.verify_extract import verify_extract
from util.arguments import get_program_args


def randomize():
    print("Starting new randomization:")
    args = get_program_args()
    config_path = Path(args.config) if args.config else CONFIG_PATH

    if not args.dryrun:
        update_progress_value(0)
        language_id = None
        if args.minimal_extract:
            config = load_config_from_file(config_path, create_if_blank=True)
            lang_name = config.settings[0].settings["language"].value
            language_id = LANGUAGE_NAME_TO_FILE_ID.get(lang_name)
        verify_extract(minimal=args.minimal_extract, language_id=language_id)

    update_progress_value(5)
    worlds = generate(config_path)

    if args.output:
        output_override = Path(args.output)
        for world in worlds:
            world.config.output_dir = output_override

    if not args.dryrun:
        patch_handler = AllPatchHandler(worlds[0])
        patch_handler.do_all_patches()

    tracker_path = (
        Path(args.export_tracker)
        if args.export_tracker
        else (
            None
            if args.dryrun
            else worlds[0].config.output_dir / "tracker_seed.json"
        )
    )
    if tracker_path is not None:
        export_tracker_bundle(worlds, tracker_path)
        print(f"Tracker seed bundle written to: {tracker_path.as_posix()}")

    print("Randomization complete!")
    update_progress_value(100)

    if not args.dryrun:
        print(f"\nHash: {worlds[0].config.get_hash()}")
        print(
            f"The randomizer patch can be found at: {worlds[0].config.output_dir.as_posix()}"
        )
