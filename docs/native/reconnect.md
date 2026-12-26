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

The first executable invocation creates and removes a virtual source five times, sending
1,000 each of note on, note off, CC, pitch bend and channel pressure per
cycle. Each batch spans two timestamped CoreMIDI packets. A SysEx message
is sent in three separate packet lists. The probe compares a byte digest
against a simultaneously open JUCE input and checks that timestamps are
positive and monotonic for both inputs. It closes the JUCE reference while
the source is valid, removes the source, and closes the new input.

On macOS arm64 with JUCE 8.0.10, all five cycles delivered exactly 1,000
of each channel message and one SysEx, with matching digests, zero timestamp
errors and no CoreMIDI error diagnostics. The adapter uses JUCE's byte
concatenator and message construction. The adapter allocates its receiver
and block at open time, and performs no additional allocation in its callback.
Long SysEx can grow the concatenator buffer, as in JUCE.

The idle option tests only numeric sources backed by a CoreMIDI entity and returns 77 if none are available. The Scarlett 18i20 USB opened and closed five times without data. An independent 120-second passive listener also counted zero packets. No physical traffic or cable removal is claimed.

## Integrated regression

After the initial port fix the full Debug app still logged ten errors each at JUCE 8 lines 388, 394 and 402 during five removals. CoreMIDI could still list an endpoint after its properties became invalid. The standalone and port list now defer the poll when a listed source returns -50. The asynchronous window resize is cancelled on teardown. A source can still disappear between the check and JUCE enumeration. Composite JUCE IDs retain the original fallback.

The probe now checks that the removed ID disappears within 50 polls spaced 10 ms apart. Run the two executables above serially. A previous idle test that opened every listed input raced another test's disappearing virtual source. The entity-only test avoids that false physical classification. Pinned JUCE 7 Release and JUCE 8 Release and Debug each passed all five cycles, the byte and time checks, source disappearance and idle checks without -50 or JUCE assertions.

For a separate full application test launch the unpacked JUCE 7 or 8 Debug app executable with stderr captured. Run `swift tests/VirtualReconnect.swift` in an isolated MIDI environment, wait one second and quit normally. The virtual source broadcasts to listening clients. Five cycles produced no CoreMIDI diagnostics and no JUCE assertion. The direct executable launch logged a macOS sandbox extension warning. The app stayed responsive and exited normally. Per-message counts above belong to the callback probe.
