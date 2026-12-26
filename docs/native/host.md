# macOS AU host verification

The AU was tested on macOS arm64 with Apple AU Validation Tool 1.10.0 and a
Cocoa host using the Audio Unit v2 API. The original candidate was
`c9300db`, built with JUCE 8.0.10 and locally ad-hoc signed after staging.
The host creates actual AU instances and Cocoa views, renders MIDI on a
concurrent thread, and checks the MIDI output callback byte for byte.

From the repository root, with a built AU bundle and Xcode command-line tools

```sh
python3 tests/run_au_host.py /absolute/path/to/ShowMIDI.component
```

The script stages a uniquely named temporary component in the user's
Audio Units folder and removes it on exit. It runs `auval -v aumi shmi Uwyn
-r 3 -stress 10` and compiles and runs [AUHost.mm](../../tests/AUHost.mm).
Use an environment without another registered AU with the same component
IDs. The script does not install a distribution build. The registration
service may take longer than the 12 second delay on some machines.

On the original candidate, auval returned 0 for three validations, including
Cocoa UI and host callback checks. The host completed 100 editor cycles,
5,859 render blocks and 5,859 output packets with zero mismatches. The
hosted test uses generated CC 74, channel 1, value 80. A purpose-built host
does not establish DAW-specific behaviour, physical device delivery or
release signing.

[VirtualController.swift](../../tests/VirtualController.swift) creates a
temporary CoreMIDI source and sends CC 74 values for 60 seconds, then
disposes it. Compile with `swiftc tests/VirtualController.swift -o
/tmp/showmidi-virtual-controller`. MIDI is broadcast from the new source,
so use an isolated test environment and select a software instrument
track without external MIDI routing.

## Logic Pro

Logic Pro 13.0.1 loaded the staged AU as a MIDI FX in a new disposable
software-instrument project. The editor opened and its graph control
responded. Playback of an imported synthetic controller sequence and a
separate temporary CoreMIDI source were tried. The editor showed the
ShowMIDI heading without channel rows in these attempts. The source's
delivery to the Logic track was not independently established, so live
display and DAW pass-through remain unverified. The test projects were
discarded and the temporary AU registration and MIDI source removed.
No physical MIDI device was tested.

## Integrated AU verification at `307459c`

The pinned JUCE 7 AU initially failed auval's default-format check. Its wrapper creates a stereo output bus for timing but reported channel capabilities from a processor with no buses. ShowMIDI now declares a silent stereo timing output only when loaded as a JUCE 7 macOS AU. The MIDI buffer remains unchanged. JUCE 8 handles this in its wrapper.

Run the script above with `--captures /tmp/new-showmidi-captures` using a new output directory per build. It compares the first view before transmission and after 500 ms of CC input, then continues teardown under load. The test checks a nonempty pixel change. Inspect the [idle](au/idle.png) and [active](au/cc74.png) captures for CH 1, CC 74 and value 80. These are the AU view in a 500 × 700 test window, not Logic screenshots.

| Release AU | auval passes | Editor cycles | Render blocks / output packets | Mismatches |
|---|---|---|---|---|
| Pinned JUCE 7 with SDK adapter | 3/3 | 100 | 6,276 / 6,276 | 0 |
| JUCE 8 override | 3/3 | 100 | 8,170 / 8,170 | 0 |

Both first-view comparisons changed under input. Temporary registrations were removed. The earlier Logic experiment used the JUCE 8 override. Confirm track input independently and compare downstream events in a DAW before accepting DAW delivery.
