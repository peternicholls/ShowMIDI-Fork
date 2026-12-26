#!/usr/bin/env python3
"""Stage local CMake test products without changing the original signatures."""
import argparse
import plistlib
import subprocess
import tempfile
from pathlib import Path


def stage(product, destination):
    contents = product / "Contents"
    with (contents / "Info.plist").open("rb") as stream:
        info = plistlib.load(stream)
    if (info.get("CFBundleExecutable") != "ShowMIDI"
            or info.get("CFBundleIdentifier") != "com.uwyn.showmidi"
            or info.get("CFBundlePackageType") != ("APPL" if product.suffix == ".app" else "BNDL")):
        raise ValueError(f"Unexpected ShowMIDI metadata in {product}")
    if product.is_symlink() or any(path.is_symlink() for path in product.rglob("*")):
        raise ValueError(f"Unexpected symlink in {product}")
    target = destination / product.name
    if target.exists() or target.is_symlink():
        raise FileExistsError(target)
    subprocess.run(["ditto", "--norsrc", "--noextattr", product, target], check=True)
    subprocess.run(["codesign", "--force", "--sign", "-", target], check=True)
    subprocess.run(["codesign", "--verify", "--deep", "--strict", target], check=True)
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("products", type=Path, help="ShowMIDI_artefacts/Debug or Release")
    args = parser.parse_args()
    output = Path(tempfile.mkdtemp(prefix="ShowMIDI-local-"))
    for source in ("Standalone/ShowMIDI.app", "AU/ShowMIDI.component", "VST3/ShowMIDI.vst3"):
        stage(args.products.resolve() / source, output)
    print(output)
