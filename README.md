# ShowMIDI — independent development fork

<img align="right" src="Design/icon.png" width="120" alt="ShowMIDI icon" />

ShowMIDI is a real-time MIDI monitor built with [JUCE](https://juce.com/). It groups activity by device and channel so you can see which notes are held, how a controller is moving and what your instrument is sending. Use it as a standalone application or as a MIDI effect in a compatible host.

## Fork status

[Peter Nicholls](https://github.com/peternicholls) maintains this fork independently of [Geert Bevin’s original ShowMIDI](https://github.com/gbevin/ShowMIDI). Both projects have continued to evolve since they branched. Work here focuses on keeping the display responsive during dense MIDI traffic, making the interface consistent across monitors and improving desktop builds. Changes are tracked and tested in this repository, so fixes and release dates can differ from upstream.

**Start with [`develop`](https://github.com/peternicholls/ShowMIDI-Fork/tree/develop) for the latest integrated work.** GitHub opens `main` by default. [PR #40](https://github.com/peternicholls/ShowMIDI-Fork/pull/40) integrated the desktop, MIDI and rendering changes described below into `develop`. See the [development tracker](https://github.com/peternicholls/ShowMIDI-Fork/issues/39) for open checks and the [fork’s issue list](https://github.com/peternicholls/ShowMIDI-Fork/issues) to report problems with this version.

### What has changed in the fork

- **Desktop layout** now uses JUCE’s logical coordinates so the display scales once when a window moves between monitors. Narrow views stack controllers below notes and wrap SysEx bytes.
- **MIDI monitoring** uses a bounded queue to separate incoming events from drawing. Closing an editor detaches its display while the processor continues passing MIDI through. If the queue fills, the display resets to avoid leaving stale notes on screen. See [MIDI threading and overload behaviour](https://github.com/peternicholls/ShowMIDI-Fork/blob/develop/docs/midi-threading.md).
- **Graphs** keep up to 512 samples per history, using the latest value in each 50 ms interval. Very short peaks can be combined. Reset releases the history storage.
- **Themes** refresh open editors, combine rapid colour previews and preserve the previous theme when an import fails validation.
- **macOS** has fixes for disappearing CoreMIDI sources and Audio Unit channel reporting, plus an opt-in build path for the pinned JUCE 7.0.12 dependency on newer SDKs.

## Downloads and verification

This fork has no published GitHub releases yet. Check [fork releases](https://github.com/peternicholls/ShowMIDI-Fork/releases) for future builds or [build from source](#build-from-source). For the original project’s binaries, use [upstream releases](https://github.com/gbevin/ShowMIDI/releases).

The following results cover the [local verification for PR #40](https://github.com/peternicholls/ShowMIDI-Fork/blob/develop/docs/native/README.md). Development builds have not been cleared for distribution.

| Platform | Verified locally | Still open |
| --- | --- | --- |
| macOS arm64 | Debug and strict Release builds, mixed 1×/2× displays, virtual MIDI reconnects, AU validation and MIDI pass-through in a Cocoa test host | Logic Pro loaded the effect, but the editor showed no channel activity during playback. Track input, physical MIDI traffic, VST3 runtime and distribution signing remain unverified. |
| Linux arm64 | Debug and strict Release builds, Standalone launch under Xvfb, rendering, theme and memory checks | Physical HiDPI displays, ALSA MIDI input, plug-in hosting and occasional slow frames |
| Windows x64 | VS2022 build instructions are available | Builds, runtime and DPI checks need a working Windows environment |

## Using ShowMIDI

Open the standalone application to see connected MIDI inputs in columns. Expand the left panel to show or hide individual devices. Hold **Alt** or **Option** while clicking a device’s icon or name to show or hide all ports together.

Open **Settings → Idle Devices → auto-hide** to hide inactive columns after twice the message timeout. With **never**, a column stays visible from its first message until you clear the display. Right-click or Command/Ctrl-click a port to pin or unpin it. Hiding a port removes its pin. Activity dots still show traffic from hidden ports.

The settings button opens a separate, scrollable column beside the device columns. Click it again or use the close button to restore the previous width.

Newly active channels appear at the top of their device column. They keep their positions while visible. Switch between horizontal bars for current values and scrolling graphs for recent changes.

| Key | Action |
| --- | --- |
| **Space** | Pause or resume the display. Incoming MIDI continues while paused. |
| **V** | Switch between bars and graphs. |
| **Delete** or **Backspace** | Clear displayed activity and history. |

In a DAW, insert ShowMIDI as a MIDI effect on the track you want to inspect. The host and plug-in format determine which messages reach the monitor.

### Messages and indicators

| Group | Display |
| --- | --- |
| Notes and expression | Note on/off with velocity (ON/OFF), channel pressure (CP), polyphonic key pressure (PP), pitch bend (PB) |
| Controllers and programs | Control change (CC), high-resolution 14-bit control change (HRCC), program change (PRGM) |
| Parameters and zones | Registered and non-registered parameters (RPN/NRPN), MPE manager and lower/upper zones |
| Timing and system | Smoothed whole-BPM tempo, Song Position Pointer (bar.beat.sixteenth in 4/4, starting at 1.1.1), start, continue, stop and system exclusive (SysEx) |

### Display examples

These original ShowMIDI examples illustrate the two display modes. See the fork’s [current desktop captures](https://github.com/peternicholls/ShowMIDI-Fork/blob/develop/docs/native/dpi.md) for the revised layout.

<img src="Design/showmidi-1.0.0-line.png" alt="ShowMIDI showing current MIDI values as horizontal bars" width="640" />

<img src="Design/showmidi-1.0.0-graph.png" alt="ShowMIDI showing MIDI values over time as scrolling graphs" width="640" />

## Themes

Edit and save colours in the application or import a theme from the [included SVG files](Themes/). When downloading from GitHub, save the raw SVG file.

![bstation theme](Themes/bstation.svg)
![classic light theme](Themes/classic%20light.svg)
![darcula theme](Themes/darcula.svg)
![dark theme](Themes/dark.svg)
![disco theme](Themes/disco.svg)
![light theme](Themes/light.svg)
![mouha theme](Themes/mouha.svg)

## Build from source

Clone the development branch with its dependencies.

```sh
git clone --branch develop --recurse-submodules https://github.com/peternicholls/ShowMIDI-Fork.git
cd ShowMIDI-Fork
```

For an existing checkout, switch to your development branch and run `git submodule update --init --recursive`. See [desktop build instructions](https://github.com/peternicholls/ShowMIDI-Fork/blob/develop/docs/desktop-builds.md) for platform dependencies, Debug archives and strict Release checks.

On Linux, after installing the listed dependencies, build the Debug standalone application and VST3 plug-in with CMake.

```sh
python3 scripts/desktop_build.py
cmake --build build/desktop-Linux-Debug --target ShowMIDI_VST3
./build/desktop-Linux-Debug/ShowMIDI_artefacts/Debug/Standalone/ShowMIDI
```

On macOS SDK 27, follow the [JUCE 7 compatibility instructions](https://github.com/peternicholls/ShowMIDI-Fork/blob/develop/docs/native/sdk.md) before configuring. The adapter is opt-in. The local Xcode 27 Debug build used a 12.0 deployment target. The project default remains 11.7.

## Contributing and project history

Read the [contributing guide](CONTRIBUTING.md) and open feature pull requests against `develop`. Include the platform, build revision and steps to reproduce any issue.

- [Changelog](CHANGELOG.md)
- [Statistics dashboard](STATISTICS.md)
- [GNU General Public License](COPYING.md)

## Original project and credits

[Geert Bevin](https://uwyn.com) created ShowMIDI and [Stephen Petoniak](https://spetoniak.com) designed its interface. [Peter Nicholls](https://github.com/peternicholls) maintains this fork.

Explore the original project’s [video introduction](https://uwyn.com/showmidi-tutorial), [animated comparison with a traditional MIDI monitor](https://uwyn.com/images/showmidi-animation-small.gif), [forum](https://forum.uwyn.com) and [Discord community](https://discord.gg/TgsCnwqWTf).
