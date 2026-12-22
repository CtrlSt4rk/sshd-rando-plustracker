import json
import os
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), "..")))

from switch_app.scripts.prepare_switch_bundle import build_zip, stage_switch_app_files


class TestSwitchBundle(unittest.TestCase):
    def test_staged_bundle_is_self_contained_and_runs_headless(self):
        with tempfile.TemporaryDirectory() as tmpdir:
            tmp = Path(tmpdir)
            stage_root = tmp / "stage"
            app_dir = stage_switch_app_files(stage_root)

            # Confirm required files exist and bloat is excluded
            self.assertTrue((app_dir / "sshdrando.py").is_file())
            self.assertTrue((app_dir / "gui/dialogs/dialog_header.py").is_file())
            self.assertTrue((app_dir / "asm/patches/diffs").is_dir())
            self.assertFalse((app_dir / "tracker").exists())
            self.assertFalse((app_dir / "tests").exists())
            self.assertFalse((app_dir / "docs").exists())

            # Actually execute sshdrando.py from the isolated staged directory
            userdata_dir = stage_root / "switch" / "sshd-rando"
            tracker_out = userdata_dir / "tracker_seed.json"
            env = dict(os.environ)
            env["SSHD_USERDATA_DIR"] = str(userdata_dir)

            result = subprocess.run(
                [
                    sys.executable,
                    str(app_dir / "sshdrando.py"),
                    "--nogui",
                    "--dryrun",
                    "--export-tracker",
                    str(tracker_out),
                ],
                cwd=str(app_dir),
                env=env,
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(
                result.returncode,
                0,
                f"Bundle execution failed:\nSTDOUT:\n{result.stdout}\nSTDERR:\n{result.stderr}",
            )
            self.assertTrue(tracker_out.is_file())
            data = json.loads(tracker_out.read_text(encoding="utf-8"))
            self.assertEqual(data["schema_version"], 1)
            self.assertGreater(len(data["locations"]), 100)

            # Verify zip archive creation
            zip_path = tmp / "sshd-rando-switch-bundle.zip"
            build_zip(stage_root, zip_path)
            self.assertTrue(zip_path.is_file())
            with zipfile.ZipFile(zip_path, "r") as zf:
                names = set(zf.namelist())
                self.assertIn("switch/sshd-rando/app/sshdrando.py", names)
                self.assertIn("switch/sshd-rando/tracker_seed.json", names)


if __name__ == "__main__":
    unittest.main()
