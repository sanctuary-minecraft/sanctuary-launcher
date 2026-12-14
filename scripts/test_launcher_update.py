# SPDX-License-Identifier: GPL-3.0-only
import argparse
from pathlib import Path
import runpy
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import launcher_version as version


class LauncherUpdateTest(unittest.TestCase):
    def test_transition_uses_published_archives_then_the_largest_counter(self):
        tags = ["v0.2.10", "v0.2.9", "v0.2.6", "upstream/prism/11.1.1", "v0.99.0-rc1"]
        self.assertEqual(version.next_version(tags), ("0.2.10", "0.18.0"))
        self.assertEqual(version.next_version(tags + ["v0.18.0"]), ("0.18.0", "0.19.0"))
        self.assertEqual(version.next_version(tags + ["v0.99.0", "v0.100.0"]), ("0.100.0", "0.101.0"))
        for incomplete in [[], ["v0.2.9"], ["v1.0.0"]]:
            with self.assertRaises(ValueError):
                version.next_version(incomplete)

    def test_prepare_is_idempotent_and_preserves_a_conflicting_version(self):
        args = argparse.Namespace(remote=False, prepare=True, check=False)
        with tempfile.TemporaryDirectory() as root, patch.object(version, "ROOT", Path(root)), \
                patch.object(version, "git", return_value=["v0.18.0"]):
            cmake = Path(root) / "CMakeLists.txt"
            line = 'set(Launcher_RELEASE_VERSION "0.18.0" CACHE STRING "version")\n'
            cmake.write_text(line)
            for _ in range(2):
                version.run(args)
                self.assertEqual(cmake.read_text(), line.replace("0.18.0", "0.19.0"))
            cmake.write_text(line.replace("0.18.0", "0.20.0"))
            with self.assertRaises(ValueError):
                version.run(args)
            self.assertIn("0.20.0", cmake.read_text())

    def test_release_inputs_are_checked_before_extracting_update_payloads(self):
        stage = runpy.run_path(str(Path(__file__).with_name("stage-launcher-release.py")))
        with tempfile.TemporaryDirectory() as root:
            directory = Path(root)
            args = argparse.Namespace(github_assets=directory)
            for platform, name in stage["ASSETS"].items():
                with zipfile.ZipFile(directory / f"Sanctuary-Launcher-{platform}.zip", "w") as archive:
                    archive.writestr(name.replace("linux-x64", "x86_64"), platform)
            (directory / "Sanctuary-Launcher-sources.tar.gz").write_bytes(b"sources")
            sums = directory / "SHA256SUMS"
            sums.write_text("".join(f'{stage["digest"](file)}  {file.name}\n' for file in directory.iterdir()))
            stage["github_assets"](args, directory)
            self.assertEqual(args.linux.name, "Sanctuary-Launcher-linux-x64.AppImage")
            self.assertEqual(args.linux.read_bytes(), b"linux-x64")
            self.assertEqual(args.windows.read_bytes(), b"windows-x64")
            args.sources.write_bytes(b"changed")
            with self.assertRaisesRegex(ValueError, "corrupt"):
                stage["github_assets"](args, directory)


if __name__ == "__main__":
    unittest.main()
