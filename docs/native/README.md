# Native desktop verification, 26 December 2026

## Integrated follow-up

Product revision `307459c5b5cc6183c4b20a3641f75780faea1a29` on `feature/td-native-verification`, continuing from `c9300db`. The historical report below describes an older layout and the earlier SDK workaround. No change to the dependency pin, minimum deployment version, release scripts or hosted workflows.

| Platform | Compilation | Runtime evidence |
|---|---|---|
| macOS arm64, pinned JUCE 7.0.12 | Xcode Debug local 12.0 and strict Ninja Release 11.7, Standalone, AU, VST3 with [opt-in adapter](sdk.md) | Unpacked Debug launch, five virtual reconnects, native probes and AU validation passed. Adapter has snapshot limitations. |
| macOS arm64, JUCE 8.0.10 override | Same targets and local deployment versions | Debug launch, mixed displays, virtual reconnects and AU host passed. Logic Pro loaded the AU but MIDI delivery remains unconfirmed. |
| Debian 12 arm64 container, pinned JUCE 7 | Debug and strict Release Standalone and VST3 | Debug process ran five seconds under Xvfb with Openbox before timeout. No ALSA sequencer. Native probes passed. |
| Windows VS2022 x64 | Unverified | Parallels reports Windows 11 invalid. Registered config.pvs is absent. Checked local and shared Parallels locations, Spotlight and mounted data volumes. No working alternative found. No VM changes. |

### Reproduce

Use [desktop prerequisites](../desktop-builds.md), then [pinned macOS commands](sdk.md) or the Linux Release commands below. On macOS use a local build directory outside synced folders. Enable `SHOWMIDI_NATIVE_TESTS` for the probes. Run the following from the Release build directory. Linux UI probes require a display. Use Xvfb with Openbox and DejaVu fonts as described in [Linux checks](linux.md).

```sh
ctest --output-on-failure
./ShowMIDINative
./ShowMIDIThemeRegression 1
./ShowMIDIDisplayRegression
```

All four assertion-enabled CTest checks passed on both systems. They cover geometry, histories, the queue and real JUCE DeviceState replay without Graphics. Apple Clang UBSan passed geometry and GraphHistory. TSan passed MidiDisplayQueue with 2,000 reset/reopen cycles. This does not establish race freedom in drivers or hosts.

- [CoreMIDI reconnect and idle hardware](reconnect.md) covers the standalone poll and counted callback test separately.
- [Geometry and captures](dpi.md) supersede the old separator and Retina sizing. [Theme checks](theme.md) cover live editors, coalescing and persistence.
- [Linux timing and memory](linux.md) records both improvements and an unresolved late frame.
- [AU validation and Logic](host.md) distinguishes confirmed host callbacks from DAW behaviour. VST3 runtime remains unverified.
- [Local staging](../desktop-builds.md#macos-local-bundle-verification) passed strict verification for all three Debug and Release products on both JUCE versions. Debug archive extraction and signature checks passed. Altering the plist or executable failed verification. Wrong bundle identifiers failed packaging. A sandbox extension warning persisted when launching unpacked apps directly. No Developer ID, notarisation, installation acceptance or release readiness is claimed.

### Local Debug archive SHA-256

- macOS JUCE 7 at `307459c` — `813eb14d5ec4b2dc01d3c59271554acf2e75643f34f25434f68d8b6ac3feecd4`
- Linux JUCE 7 at `307459c` — `8f8c092907104b4d519fe449731c7b8109d31d36359dee6f586e48c3d5fbfb93`
- macOS JUCE 8 at `46aa2fb` — `a572df1b545f36464030223996737c6f8fabbc4f202d5bf607fff7a8c7ee063a`

## Historical checkpoint

Candidate `3b5959e` on `feature/td-native-verification`, based on `c29cdeee`. Separate macOS checkout, isolated source trees for both historical comparisons and a Debian container copy. No hosted run, installation, release or integration merge.

## Local builds

| Environment | Debug | Strict Release | Runtime |
|---|---|---|---|
| macOS 27.3.1 arm64, Xcode 27.0 27A266a, Apple Clang 21, JUCE 8.0.10 override | Xcode 12.0 deployment target, Standalone archive, AU and VST3 | Ninja 11.7 deployment target, all three linked | Debug app launched and quit normally. Native processor/editor probe passed. VST3 metadata generated. No DAW validation. |
| Debian 12 arm64, GCC 12.2, pinned JUCE 7.0.12 | Makefiles, Standalone archive and VST3 | Ninja, Standalone and VST3 | Xvfb window and native probe passed. No ALSA sequencer. X11 BadAtom diagnostics in bare Xvfb. |
| Windows | Unverified | Unverified | Parallels reports Windows 11 invalid. Requires a working VS2022 x64 environment. |

The pinned JUCE 4f43011b fails building juceaide on SDK 27 because CGWindowListCreateImage is unavailable. Xcode 27 rejects 11.7 in compiler identification. Use a separate checkout of JUCE tag 8.0.10 (3af3ce009f) on this Mac. Neither the gitlink nor the project's deployment and signing defaults changed. Raw macOS Release bundles failed strict signature checks, with a metadata error during VST3 signing. Local copies staged with `ditto --norsrc --noextattr`, ad-hoc signed with `codesign -s - --force` and checked with `codesign --verify --deep --strict` all passed. This does not establish distribution signing.

Use the dependencies in [desktop builds](../desktop-builds.md), plus Ninja. Start from the repository root.

```sh
# Mac only
export PATH_TO_JUCE=/absolute/path/to/JUCE-8.0.10
MACOSX_DEPLOYMENT_TARGET=12.0 python3 scripts/desktop_build.py
cmake --build build/desktop-Darwin-Debug --config Debug --target ShowMIDI_VST3 ShowMIDI_AU
export MACOSX_DEPLOYMENT_TARGET=11.7

# Linux only, with the pinned JUCE submodule
python3 scripts/desktop_build.py
cmake --build build/desktop-Linux-Debug --target ShowMIDI_VST3

# Both platforms
cmake -G Ninja -B build/strict -DCMAKE_BUILD_TYPE=Release -DSHOWMIDI_WERROR=ON -DSHOWMIDI_NATIVE_TESTS=ON
cmake --build build/strict -j4
# Use xvfb-run -a before the executable on headless Linux
build/strict/ShowMIDINative
```

Both compilers rejected an appended `static void showmidiWarningProbe() {}` in Source/DeviceListener.cpp as unused. Rebuild the object with `ninja -C build/strict CMakeFiles/ShowMIDI.dir/Source/DeviceListener.cpp.o`. Remove the probe and rebuild all targets. Both recovered. No third-party edits or global suppression. CMake now selects the custom Standalone entry point and declares MIDI output to match the processor and Projucer. JUCE 8 uses FontOptions with legacy metrics and GlyphArrangement.

Debug archive SHA-256, local only

- ShowMIDI-macOS-Debug.tar.gz `b6cb7a219ec387715b09a9cd63e993759aca60bbf689352a7c6145c8ecfca55a`
- ShowMIDI-Linux-Debug.tar.gz `3839f57f208048044856d2ba522610356617e84a8a84a4e2ae40571742824045`

## Device captures

[Native.cpp](../../tests/Native.cpp) takes a PNG path and optional JUCE global multiplier. macOS primary display 2×, secondary 1×. Run `build/strict/ShowMIDINative capture.png 0.625` for effective 1.25×. These are device component snapshots using JUCE graphics, without a host window. The dark fixture sends SysEx bytes 1–12, Start, channel 1 CC 101=0, 100=6, 6=1, 74=80, note 60 velocity 100 and pitch wheel 9200. This selects MPE lower zone with one member.

| Effective scale | Multiplier | bcca228c | Candidate | Editor opening size | Header pixels, right exclusive |
|---|---|---|---|---|---|
| 1× | 0.5 | [before](base-0.5.png) | [after](current-0.5.png) | 202×1200 | [24,127) |
| 1.25× | 0.625 | [before](base-0.625.png) | [after](current-0.625.png) | 244×960 | [30,158) |
| 2× | 1 | [before](base-1.png) | [after](current-1.png) | 380×600 | [48,254) |

Scanning for contiguous #66606B runs longer than 80 pixels found four one-pixel lines per candidate, identical across clock, SysEx and both channels. Baseline 1× also gave [24,127), in conflict with #30's proposed [23,126). At 1.25× and 2× the old left edge stayed at 24. New endpoints scale together. Only the legacy SVG ID, placeholder and reader retain the old spelling. The uppercase spelling audit returned zero hits in first-party code and docs.

The former 230×600 Retina editor could not fit its 300-wide device. Layout now uses the actual device and scrollbar widths and follows host resize. Moving eight static measurements to view construction eliminated eight startup assertions at juce_Displays.cpp:174. RPN 6 and MPE RANGE 1 previously overlapped. They now occupy disjoint cells. CC values stack and SysEx wraps to show all 12 bytes. The probe checks the initial minimum, grows the editor and checks the viewport. DeviceLayoutCheck passed 12,820 combinations under Apple Clang UBSan. See [the desktop checklist](../../CONTRIBUTING.md#desktop-dpi-checklist) for remaining visual checks.

Linux Xvfb 1280×1024 showed a 198×600 Standalone window and 194×600 editor at both GDK_SCALE=1 and 2. JUCE reported 1× for both. Forcing JUCE global scale 2 produced a 376×300 editor and 300-wide device. Native mixed-monitor moves, physical standard-resolution captures, hit areas, graph-mode comparisons and Windows remain open.

## Timing and teardown

Three alternating Release pairs on the Mac, effective 2×, no PNG argument. Recompile all Source cpp files at e1fa0a06 for timing or bcca228c for captures with the candidate Ninja flags and JUCE 8 objects, omitting strict warnings for old deprecated APIs. Link the historical objects before the shared archive. Use the same probe minus the theme round-trip, new width and queue assertions and concurrent teardown on historical code. Preserve the editor resize. Measure with `/usr/bin/time -l`. Each run uses 1,000 blocks of 160 CC, bend, channel pressure and note events across 16 channels, paused at 250 and resumed at 500. One synchronous component snapshot per block. Times in microseconds, p95 / maximum.

| Pair | Prior block | Candidate block | Prior render + snapshot | Candidate drain + snapshot |
|---|---|---|---|---|
| 1 | 18.333 / 83.000 | 1.625 / 16.250 | 1162.958 / 10711.167 | 951.416 / 6286.292 |
| 2 | 18.917 / 45.000 | 1.500 / 5.875 | 1164.417 / 10363.041 | 916.542 / 5088.167 |
| 3 | 18.417 / 44.167 | 1.583 / 7.334 | 1111.416 / 10395.500 | 929.834 / 6360.417 |

All six frame maxima occurred at frame zero. Candidate drain alone peaked at 39.958 µs across runs. Cold snapshot work dominates these maxima. The earlier headless maximum regression did not reproduce here. There is no model lock wait to time. This synchronous test does not measure hardware-to-screen latency or audio deadlines. Linux Xvfb still showed a 4.586 ms frame at index 686 in one run. Process peak RSS was 41.48–43.32 MB prior and 47.22–48.86 MB candidate. Only the candidate additionally ran 100 concurrent teardown cycles per process, so the difference cannot be attributed to histories.

The fixed stream had zero reported display loss and unchanged MIDI bytes. The concurrent phase exercised 100 editor create/render/reset/delete cycles per run, 2,845–2,862 concurrent blocks on Mac, verifying detached sessions and unchanged MIDI. Apple Clang ThreadSanitizer passed tests/MidiDisplayQueue.cpp including 2,000 resets. GraphHistory passed UBSan. These checks do not cover a real host's message loop. Malformed swatch rollback and processor state round-trip passed. Live multi-view invalidation and background host restore remain unverified.

A separate Debug Standalone run after the startup fix used a temporary CoreMIDI source, five connect/send/dispose cycles. Wait 600 ms after connection, send note-on, CC74, bend, pressure and note-off in each of 1,000 packets 1 ms apart, dispose, wait 600 ms and repeat. The app remained responsive and quit normally. JUCE 8.0.10 logged -50 at juce_CoreMidi_mac.mm lines 372, 388, 394 and 402 during endpoint removal. Delivery counts and disconnect cleanup remain unverified. No physical source was available.
