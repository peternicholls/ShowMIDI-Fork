// SPDX-License-Identifier: GPL-3.0-or-later
// Use in an isolated test session. A virtual source broadcasts to its listeners.
import Foundation
import CoreMIDI

var client = MIDIClientRef()
precondition(MIDIClientCreateWithBlock("ShowMIDI regression" as CFString, &client, nil) == 0)
defer { MIDIClientDispose(client) }
for cycle in 1...5 {
    var source = MIDIEndpointRef()
    precondition(MIDISourceCreate(client, "ShowMIDI probe" as CFString, &source) == 0)
    Thread.sleep(forTimeInterval: 0.6)
    var list = MIDIPacketList()
    let payload: [UInt8] = [0x90, 60, 100, 0xb0, 74, 110, 0xe0, 0, 64, 0xd0, 70, 0x80, 60, 0]
    let packet = MIDIPacketListInit(&list)
    _ = MIDIPacketListAdd(&list, MemoryLayout<MIDIPacketList>.size, packet, 0, payload.count, payload)
    precondition(list.numPackets == 1)
    for _ in 0..<1000 {
        precondition(MIDIReceived(source, &list) == 0)
        usleep(1000)
    }
    precondition(MIDIEndpointDispose(source) == 0)
    print("Sent cycle", cycle)
    Thread.sleep(forTimeInterval: 0.6)
}
