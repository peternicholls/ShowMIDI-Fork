# MIDI display threading

## Ownership

A standalone DeviceInput receives callbacks from one input. On macOS a direct CoreMIDI source uses a dedicated port and a callback gate. Other identifiers and platforms use JUCE. See [reconnect verification](native/reconnect.md). The callback object and its queue stay alive until stop and input destruction finish. Neither accesses a view. Each plug-in processor owns a separate queue. Its serial processBlock calls are the sole producer and the current editor is the sole consumer. As with the processor itself, the host must stop processing before destroying the processor. Concurrent producer calls on the same queue are unsupported.

No editor pointer crosses the audio boundary. A processor captures the session once per block and reads the host buffer without changing it. Closing or replacing an editor and resetting a device invalidate old tokens. A late packet from the preceding session cannot update the new display. There is no catch-up when reopening a closed editor. The public component and editor injection methods are message-thread only.

The 30 Hz message-thread timer drains a finite batch and updates DeviceState. Pausing first drains pending events, then copies the visible state. Incoming events continue to update the live model. Reset discards the previous session and clears both states, channel order and clock samples. Frame preparation refreshes sustained notes and prunes expired parameters before DevicePainter reads the model through a const reference. Painting and ingestion never run concurrently on that thread. The previous parameter and history mutexes are gone. The standalone device-list lock protects the list separately and is never taken from the input callback.

## Backpressure

4096 preallocated records per queue allow about 123,000 display events per second at 30 Hz if the consumer keeps up. This is a capacity calculation, not measured throughput. A record stores arrival time, source timestamp, original length and the first 21 bytes, enough for a SysEx status and 20 displayed payload bytes. JUCE message construction, history growth and parsing run on the message thread. Release/acquire publication protects slots until the consumer finishes reading. No producer waits for free space.

On saturation the queue counts rejected display events. At the next observed gap the consumer discards the incomplete batch and clears display state so a missing note-off cannot leave a stuck indication. The host MIDI buffer still passes through intact. A display value may remain absent until the source sends it again.

## Verification

Run from the repository root with assertions enabled.

```sh
g++ -std=c++17 -O1 -g -pthread -fsanitize=thread -no-pie tests/MidiDisplayQueue.cpp -o /tmp/showmidi-queue
/tmp/showmidi-queue
```

Build tests/DeviceStateReplay.cpp as a separate console executable with the same generated JuceHeader.h and JUCE modules as ShowMIDI. It needs no display or device. Exercise real Standalone input removal and reconnect, then repeated VST3/AU editor close and reopen during 16-channel playback. Include sustained notes, SysEx, bursts, pause and reset. Check for stale notes, race reports, missed final values below capacity and changes to the outgoing MIDI stream. Measure audio callback tails separately from message-thread drain and paint.
