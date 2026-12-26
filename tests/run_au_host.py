"""Validate a locally built AU with a temporary registration, removed on exit."""
import argparse
import pathlib
import subprocess
import tempfile
import time


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("bundle", type=pathlib.Path)
    parser.add_argument("--captures", type=pathlib.Path, help="new folder for the two AU snapshots")
    args = parser.parse_args()
    if args.captures:
        args.captures.mkdir(parents=True)
    components = pathlib.Path.home() / "Library/Audio/Plug-Ins/Components"
    components.mkdir(parents=True, exist_ok=True)
    # A unique directory prevents overwriting any existing component.
    with tempfile.TemporaryDirectory(prefix="ShowMIDI-TD-", suffix=".component", dir=components) as root:
        with tempfile.TemporaryDirectory(prefix="showmidi-host-") as build:
            binary = pathlib.Path(build) / "AUHost"
            subprocess.run(["clang++", "-std=c++17", "-fobjc-arc",
                            str(pathlib.Path(__file__).with_name("AUHost.mm")),
                            "-framework", "Cocoa", "-framework", "AudioToolbox",
                            "-framework", "CoreMIDI", "-o", str(binary)], check=True)
            subprocess.run(["ditto", "--norsrc", "--noextattr", str(args.bundle.resolve()), root], check=True)
            subprocess.run(["codesign", "--force", "--sign", "-", root], check=True)
            subprocess.run(["codesign", "--verify", "--deep", "--strict", root], check=True)
            time.sleep(12)
            subprocess.run(["auval", "-v", "aumi", "shmi", "Uwyn", "-r", "3", "-stress", "10"], check=True)
            subprocess.run([str(binary)] + ([str(args.captures)] if args.captures else []), check=True)


if __name__ == "__main__":
    main()
