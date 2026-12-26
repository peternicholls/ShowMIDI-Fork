#!/usr/bin/env python3
"""Build the desktop Standalone target and package a checked Debug executable."""
import os
import platform
import subprocess
import tarfile
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GENERATORS = {
    "Darwin": ["-G", "Xcode"],
    "Windows": ["-G", "Visual Studio 17 2022", "-A", "x64"],
    "Linux": ["-G", "Unix Makefiles"],
}


def package(build, system):
    standalone = build / "ShowMIDI_artefacts" / "Debug" / "Standalone"
    product = standalone / {"Darwin": "ShowMIDI.app", "Windows": "ShowMIDI.exe",
                            "Linux": "ShowMIDI"}[system]
    exe = product / "Contents/MacOS/ShowMIDI" if system == "Darwin" else product
    if not exe.is_file() or not os.access(exe, os.X_OK):
        raise RuntimeError(f"Missing or non-executable Standalone binary: {exe}")
    with exe.open("rb") as stream:
        header = stream.read(64)
    signatures = {"Linux": (b"\x7fELF",), "Windows": (b"MZ",),
                  "Darwin": (bytes.fromhex("cffaedfe"), bytes.fromhex("cafebabe"),
                             bytes.fromhex("cafebabf"))}
    if len(header) < 64 or not header.startswith(signatures[system]):
        raise RuntimeError(f"Unexpected executable header: {exe}")
    paths = product.rglob("*") if product.is_dir() else [product]
    for path in paths:
        if path.is_symlink() or path.suffix.lower() in {
            ".p12", ".pfx", ".pem", ".key", ".mobileprovision", ".provisionprofile"
        }:
            raise RuntimeError(f"Unexpected packaging input: {path}")
    archive = build / f"ShowMIDI-{'macOS' if system == 'Darwin' else system}-Debug.tar.gz"
    with tempfile.TemporaryDirectory() as temp:
        if system == "Darwin":
            from stage_macos import stage
            product = stage(product, Path(temp))
        with tarfile.open(archive, "w:gz") as output:
            output.add(product, arcname=product.name)
    print(archive)


def main():
    system = platform.system()
    build = ROOT / "build" / f"desktop-{system}-Debug"
    subprocess.run(["cmake", "-S", ROOT, "-B", build, *GENERATORS[system],
                    "-DCMAKE_BUILD_TYPE=Debug"], check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Debug",
                    "--target", "ShowMIDI_Standalone", "--parallel", "2"], check=True)
    package(build, system)


if __name__ == "__main__":
    main()
