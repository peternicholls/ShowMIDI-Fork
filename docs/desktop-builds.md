# Local desktop checks

From the repository root run `git submodule update --init --recursive`. Install Python 3.9+ and CMake 3.22+ with the native toolchain. Use a clean checkout for each platform.

| Host | Prerequisites | Command |
|---|---|---|
| macOS | Xcode with command-line tools, Ninja for strict Release | `python3 scripts/desktop_build.py` |
| Windows | Visual Studio 2022 with Desktop development with C++, Windows SDK | `python scripts/desktop_build.py` |
| Ubuntu | `sudo apt install build-essential pkg-config cmake python3 libasound2-dev libfreetype6-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev` | `python3 scripts/desktop_build.py` |

The script builds ShowMIDI_Standalone in Debug via Xcode, VS2022 x64 or Unix Makefiles. Only use the printed archive from a successful run. It checks the file type signature and executable access before creating a platform-specific tarball in `build/desktop-*-Debug/`. This is a structural check. On a graphical desktop, unpack and launch the app, exercise a virtual MIDI input, close and record the result with OS, revision and toolchain. Record a skipped launch on headless machines.

The existing CMake project requests deployment target 11.7 and disables Xcode signing for local builds. Check the effective SDK and deployment target in Xcode build settings. This script changes neither signing nor sandbox policy. Keep distribution credentials and profiles outside the build tree. Debug archives are for testing only.

## Strict Release

Configure in a separate directory with `cmake -S . -B build/strict -DCMAKE_BUILD_TYPE=Release -DSHOWMIDI_WERROR=ON`. Add `-G Ninja` on macOS or `-G "Visual Studio 17 2022" -A x64` on Windows. Then run `cmake --build build/strict --config Release --verbose`. Inspect compiler lines for first-party Source files and JUCE modules. Only first-party translation units should receive the strict flag. Diagnostics from headers included by those units can still fail them.

Check the failure path in a disposable checkout by adding a function with an unused local variable to a compiled Source cpp file. Rebuild and confirm the diagnostic fails the build. Remove the probe and rebuild cleanly. Record compiler, exact diagnostic, revision and both outcomes. The Xcode generator cannot express per-source configuration conditions, so use Ninja with Apple Clang for the strict check. Normal Debug builds remain unaffected.

## macOS local bundle verification

The Debug packager now validates the bundle ID, executable and package type and ad-hoc signs a temporary copy before archiving. On a File Provider volume, Finder metadata on the bundle can prevent signing. The linker signature alone leaves Info.plist unbound. Use a local, unsynchronised build directory to avoid metadata during JUCE's own VST3 generation. Stage all three final products after the build with the following commands, substituting the actual build path.

```sh
products=build/strict/ShowMIDI_artefacts/Release
staged=$(python3 scripts/stage_macos.py "$products") || exit 1
for product in "$staged"/ShowMIDI.*; do
    codesign --verify --deep --strict --verbose=2 "$product" || exit 1
done
# After the standard Debug build, including intentional rejection checks
python3 -B tests/MacPackaging.py
```

The helper creates a new temporary directory, copies with `ditto --norsrc --noextattr` and signs only those copies. Keep the staged output on a local volume. This workflow tests bundle integrity locally. Developer ID signing, hardened runtime, entitlements and notarisation remain separate release steps.
