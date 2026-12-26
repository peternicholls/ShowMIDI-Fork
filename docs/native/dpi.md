# Desktop display regression

The original 1× separator occupied [24,127). #30 specifies [23,126).
The current helper uses [23,126) and preserves the 103-unit width. Clock,
SysEx and channel separators use the same helper. The one-unit shift is
intentional. #31's shared drawing path remains in use.

Desktop JUCE bounds and Graphics use logical coordinates. The peer scales
them for each display. The former primary-display multiplier made the
device 300 logical units wide on a 2× Mac, including after moving to a 1×
display. Desktop layout and font helpers now retain logical units. Mobile
keeps its previous policy.

## Reproduce

Build the optional native tests as described in [native verification](README.md).
Run from the repository root with two displays connected.

```sh
cmake --build build/strict --target ShowMIDIDisplayRegression
build/strict/ShowMIDIDisplayRegression /tmp/showmidi-display-captures
clang++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined tests/DeviceLayoutCheck.cpp -o /tmp/showmidi-layout-check
/tmp/showmidi-layout-check
```

The window moves from the first display to the second and back. The probe
checks the window's screen position, JUCE component hit routing, narrow
bounds, repeatable graph rendering at three heights and differences from
bar mode. It writes component snapshots at each display's raster scale.
A separate 1.25× snapshot exercises fractional rasterisation. The probe
uses synthetic MIDI and does not test a DAW or physical MIDI device.

## macOS results

Apple M2 Ultra, macOS 27.3.1, JUCE 8.0.10, Apple Clang 21. Studio Display
reported 2× and Thunderbolt Display reported 1×. The native window moved
2× → 1× → 2×. The device remained 150 × 600 logical units. Hit routing
and nine narrow widths (1, 12, 23, 24, 40, 75, 100, 150 and 320)
passed on each visit. Geometry also passed 12,820 width and scale
combinations under UBSan, plus integer limit cases. The mixed-display
probe also passed with Debug assertions enabled and no JUCE assertion
diagnostics. This local run recompiled the first-party units with DEBUG
and linked the existing macOS Debug JUCE archive.

| Capture | Raster size | Separator pixels, right exclusive |
|---|---|---|
| [Retina bar](dpi/display-0-bar.png) | 300 × 1200 | [46,252) |
| [Retina graph](dpi/display-0-graph-2.png) | 300 × 1200 | [46,252) |
| [Standard bar](dpi/display-1-bar.png) | 150 × 600 | [23,126) |
| [Standard graph](dpi/display-1-graph-2.png) | 150 × 600 | [23,126) |
| [Fractional graph](dpi/scale-1.25-graph-2.png) | 188 × 750 | Raster edges near [29,157) |

The 1.25× image is a scaled component snapshot, not a physical 125% display.
The physical display moves use a native window. The images capture the
component, including its graph, rather than the compositor or a DAW.
Windows scale combinations, Linux desktop backend variation and real
host interaction remain separate checks.

## Fixed-input replay after integration

The JUCE 8 Release probe at `46aa2fb` renders the [original dark fixture](README.md#device-captures) with explicit raster scaling. From the build directory run `./ShowMIDINative final-1.png 1` and repeat with 1.25 and 2 as both the filename suffix and scale. The editor opens at 194 × 600 and the device at 150 × 600 logical units across all three runs.

| Scale | Original | Current | Result |
|---|---|---|---|
| 1× | [before](base-0.5.png) | [after](dpi/final-1.png) | All four lines [23,126), width 103 |
| 1.25× | [before](base-0.625.png) | [after](dpi/final-1.25.png) | Clock solid interior [29,157), fractional antialiasing |
| 2× | [before](base-1.png) | [after](dpi/final-2.png) | [46,252), two physical pixels thick |

Count exact RGB (102,96,107) runs longer than 80 pixels. At 1× these occur at y 44, 130, 162 and 202. The label and value for RPN 6 occupy separate cells, all 12 SysEx bytes are legible and CC values stack under the note. The new raster multiplier controls snapshot density independently of logical layout. Earlier images used the primary scale inside layout.

Linux Debian 12 Xvfb with Openbox reported one 1280 × 1024 display at scale 1 for both GDK_SCALE=1 and 2. Both window probes passed. Openbox provides the window manager atoms missing in bare Xvfb. Neither setting verified a physical Linux HiDPI screen.
