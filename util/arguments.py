import argparse


def get_program_args():

    parser = argparse.ArgumentParser(
        description="A randomizer for The Legend of Zelda: Skyward Sword HD."
    )

    parser.add_argument(
        "--nogui",
        dest="nogui",
        action="store_true",
        help="Runs the randomizer without a GUI.",
    )

    parser.add_argument(
        "--debug",
        action="store_true",
        help="Generates a debug log when running the rando.",
    )

    parser.add_argument(
        "--dryrun",
        action="store_true",
        help="Skip generating patch files.",
    )

    parser.add_argument(
        "--config",
        type=str,
        default=None,
        help="Path to config.yaml to use instead of the default config path.",
    )

    parser.add_argument(
        "--output",
        type=str,
        default=None,
        help="Override the randomizer output directory.",
    )

    parser.add_argument(
        "--minimal-extract",
        action="store_true",
        help="Only verify the game extract files needed for the configured language.",
    )

    parser.add_argument(
        "--export-tracker",
        type=str,
        default=None,
        help="Path to write tracker_seed.json (defaults to <output_dir>/tracker_seed.json).",
    )

    # parser.print_help()
    import sys

    if "pytest" in sys.modules or "unittest" in sys.modules:
        args, _unknown = parser.parse_known_args()
    else:
        args = parser.parse_args()

    return args
