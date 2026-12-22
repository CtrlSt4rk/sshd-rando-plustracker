import json
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))

import filepathconstants
from constants.verificationconstants import BASE_VER_FILE_HASHES, IMPORTANT_FILE_HASHS
from logic.config import (
    create_default_config,
    load_config_from_file,
    write_config_to_file,
)
from logic.generate import generate
from randomizer.tracker_export import build_tracker_bundle, export_tracker_bundle
from randomizer.verify_extract import (
    SSHDExtractError,
    get_required_extract_hashes,
    verify_extract,
)


class TestMilestone1(unittest.TestCase):
    def test_minimal_extract_hashes_subset(self):
        required = get_required_extract_hashes(minimal=True, language_id="en_US")
        self.assertEqual(len(required), 12)
        self.assertIn("exefs/main", required)
        self.assertIn("exefs/subsdk1", required)
        self.assertIn("exefs/sdk", required)
        self.assertNotIn("exefs/main.npdm", required)
        self.assertIn("romfs/Object/NX/ObjectPack.arc.LZ", required)
        self.assertIn("romfs/US/Object/en_US/0-Common.arc", required)
        self.assertNotIn("romfs/EU/Object/de_DE/0-Common.arc", required)

    def test_verify_extract_minimal_success_and_100_rejection(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            extract_root = Path(tmpdir) / "sshd_extract"
            exefs_dir = extract_root / "exefs"
            romfs_dir = extract_root / "romfs"
            (romfs_dir / "Stage").mkdir(parents=True)
            exefs_dir.mkdir(parents=True)

            required = get_required_extract_hashes(minimal=True, language_id="en_US")
            fake_payloads = {rel: b"fake-payload-" + rel.encode() for rel in required}

            import hashlib

            fake_hashes = dict(IMPORTANT_FILE_HASHS)
            for rel, data in fake_payloads.items():
                dest = extract_root / rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
                fake_hashes[rel] = hashlib.sha256(data).hexdigest()

            with (
                mock.patch("randomizer.verify_extract.SSHD_EXTRACT_PATH", extract_root),
                mock.patch("randomizer.verify_extract.EXEFS_EXTRACT_PATH", exefs_dir),
                mock.patch("randomizer.verify_extract.ROMFS_EXTRACT_PATH", romfs_dir),
                mock.patch(
                    "randomizer.verify_extract.IMPORTANT_FILE_HASHS", fake_hashes
                ),
            ):
                verify_extract(minimal=True, language_id="en_US")

                # Replace exefs/main with a 1.0.0-hashed payload and confirm clear error
                v100_bytes = b"version-1-0-0"
                v100_hash = hashlib.sha256(v100_bytes).hexdigest()
                (extract_root / "exefs/main").write_bytes(v100_bytes)
                with mock.patch(
                    "randomizer.verify_extract.BASE_VER_FILE_HASHES",
                    {**BASE_VER_FILE_HASHES, "exefs/main": v100_hash},
                ):
                    with self.assertRaises(SSHDExtractError) as ctx:
                        verify_extract(minimal=True, language_id="en_US")
                    self.assertIn("1.0.0", str(ctx.exception))

    def test_tracker_bundle_export_with_and_without_spoilers(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            tmp_path = Path(tmpdir)
            cfg_path = tmp_path / "config.yaml"
            create_default_config(cfg_path)
            cfg = load_config_from_file(cfg_path)
            cfg.seed = "Milestone1TestSeed"
            cfg.generate_spoiler_log = False
            write_config_to_file(cfg_path, cfg, write_preferences=False)

            with mock.patch.object(
                filepathconstants, "SPOILER_LOGS_PATH", tmp_path / "logs"
            ):
                worlds = generate(cfg_path)

            bundle = build_tracker_bundle(worlds)
            self.assertEqual(bundle["schema_version"], 1)
            self.assertEqual(bundle["meta"]["seed"], "Milestone1TestSeed")
            self.assertFalse(bundle["meta"]["spoiler_included"])
            self.assertIn("file_mgr", bundle["meta"]["symbols_v101"])
            self.assertGreater(len(bundle["items"]), 20)
            self.assertGreater(len(bundle["areas"]), 10)
            self.assertGreater(len(bundle["locations"]), 100)

            for loc in bundle["locations"]:
                self.assertNotIn("spoiler_item", loc)
                self.assertIn("op", loc["requirement"])
            for ent in bundle["entrances"]:
                self.assertNotIn("replaces", ent)

            # Now test with spoiler log enabled and export to disk
            out_json = tmp_path / "out" / "tracker_seed.json"
            worlds[0].config.generate_spoiler_log = True
            export_tracker_bundle(worlds, out_json)
            loaded = json.loads(out_json.read_text(encoding="utf-8"))
            self.assertTrue(loaded["meta"]["spoiler_included"])
            self.assertTrue(any("spoiler_item" in loc for loc in loaded["locations"]))


if __name__ == "__main__":
    unittest.main()
