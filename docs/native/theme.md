# Theme regression

The processor broadcasts settings changes to each open editor. Colour previews
coalesce through the message loop, and closing an editor commits a pending
preview. Host state restoration is validated and queued for the message thread
when called from a worker. State requests on workers return the latest pending
or cached serialized state. The cache is refreshed on settings changes and
message-thread state requests. Theme fields currently contain colours only,
so these notifications do not request layout.

Build and run locally from the repository root with the dependencies in
[desktop builds](../desktop-builds.md).

```sh
cmake -G Ninja -B build/theme -DCMAKE_BUILD_TYPE=Release -DSHOWMIDI_NATIVE_TESTS=ON
cmake --build build/theme --target ShowMIDIThemeRegression -j4
build/theme/ShowMIDIThemeRegression 1
build/theme/ShowMIDIThemeRegression 0.625
```

On macOS SDK 27 use the separate JUCE 8.0.10 path and local deployment
settings documented in [native verification](README.md). On headless Linux
run under `xvfb-run -a`. The argument is JUCE's global scale multiplier,
so effective scale depends on the display.

The test runs a real JUCE message loop with two editor instances. It checks
20 preview invalidations coalesce into one callback, preview commit, repeated
valid imports, malformed multi-file rollback and cancellation, unchanged
editor bounds after colour changes, worker-thread restoration and immediate
pending-state readback, both editor snapshots, closing one editor with a
notification pending, and state restoration into a newly opened editor.

On macOS arm64, Apple Clang 21 and JUCE 8.0.10, the regression passed with
multipliers 1 and 0.625 (effective 2× and 1.25× on the primary display).
Three change notifications were observed per run. The test verifies editor
snapshot colours and notification delivery in a native message loop. It does
not exercise an actual host window or physical colour picker. Windows and
host-specific restore behaviour remain unverified.

## Integrated repeats

The real message-loop test also passed with the pinned JUCE 7 macOS adapter at multipliers 1 and 0.625, macOS JUCE 8 Debug and Release, and Debian Xvfb at multipliers 1 and 2. Each printed three notifications. The editor bounds remained constant with desktop logical layout. The two open editors are for theme observation. Only one editor at a time consumes processor MIDI. Host restoration here is a worker calling the processor API, independent of the Logic experiment.
