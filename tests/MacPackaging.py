# SPDX-License-Identifier: GPL-3.0-or-later
"""Check the local Debug archive from a macOS CMake build."""
import plistlib
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from desktop_build import package


@unittest.skipUnless(sys.platform == "darwin", "macOS codesign required")
class MacPackaging(unittest.TestCase):
    def test_archive(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            app = root / "ShowMIDI_artefacts/Debug/Standalone/ShowMIDI.app"
            shutil.copytree(ROOT / "build/desktop-Darwin-Debug" / app.relative_to(root), app)
            package(root, "Darwin")
            with tarfile.open(root / "ShowMIDI-macOS-Debug.tar.gz") as archive:
                archive.extractall(root)
            signed = root / app.name
            verify = ["codesign", "--verify", "--deep", "--strict", signed]
            subprocess.run(verify, check=True)
            for path in (signed / "Contents/Info.plist", signed / "Contents/MacOS/ShowMIDI"):
                original = path.read_bytes()
                path.write_bytes(original + b"123")
                self.assertNotEqual(subprocess.call(verify), 0)
                path.write_bytes(original)
                subprocess.run(verify, check=True)
            plist = app / "Contents/Info.plist"
            info = plistlib.loads(plist.read_bytes())
            info["CFBundleIdentifier"] = "invalid"
            plist.write_bytes(plistlib.dumps(info))
            with self.assertRaises(ValueError):
                package(root, "Darwin")


if __name__ == "__main__":
    unittest.main()
