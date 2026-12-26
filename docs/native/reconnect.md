# CoreMIDI input removal and reconnect

The JUCE macOS input destructor disconnects its source even if CoreMIDI has
already disposed it. The resulting `-50` diagnostics were reproduced after
virtual source removal. The standalone input now owns a CoreMIDI port for
identifiers that resolve directly to a source. Disposing the port disconnects
the source without referencing the removed endpoint. JUCE remains the fallback
for identifiers that describe a device or connection instead of a source.
Other operating systems continue using JUCE.

The receiver closes its callback gate before disposing the port, and waits
for in-flight callbacks on the closing thread. It uses JUCE's MIDI byte
concatenator, including SysEx handling. The MIDI thread does not wait on a
lock. Concurrent calls on the same port are counted and the display is reset
on the message thread if a packet list was skipped. The concatenator can
allocate for long SysEx messages, as in JUCE's input path.

## Local regression

Build the opt-in native tests with the macOS JUCE override documented in
[the desktop report](README.md). Run from the repository root.

```sh
cmake -G Ninja -B build/strict -DCMAKE_BUILD_TYPE=Release \
  -DSHOWMIDI_WERROR=ON -DSHOWMIDI_NATIVE_TESTS=ON
cmake --build build/strict --target ShowMIDICoreMidiReconnect -j2
build/strict/ShowMIDICoreMidiReconnect
build/strict/ShowMIDICoreMidiReconnect --physical-idle
```

The first command creates and removes a virtual source five times, sending
1,000 each of note on, note off, CC, pitch bend and channel pressure per
cycle. It waits for delivery before removing the source, then closes the
input. On macOS arm64 with JUCE 8.0.10, all five cycles delivered exactly
1,000 of each message and produced no CoreMIDI error diagnostics.

The idle option opens and closes each currently listed input five times.
The Scarlett 18i20 USB opened and closed successfully with zero messages
observed during this idle check. Logic Pro Virtual Out also opened and
closed. Physical key presses, device unplug during traffic, and host
latency require separate acceptance checks. JUCE fallback identifiers and
races during JUCE device enumeration can still produce upstream diagnostics
when hardware disappears.
