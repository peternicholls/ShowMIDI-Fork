// SPDX-License-Identifier: GPL-3.0-or-later
import CoreMIDI
import Foundation

var client = MIDIClientRef()
var source = MIDIEndpointRef()
precondition(MIDIClientCreateWithBlock("ShowMIDI host test" as CFString, &client, nil) == 0)
precondition(MIDISourceCreate(client, "ShowMIDI host test source" as CFString, &source) == 0)
defer {
    MIDIEndpointDispose(source)
    MIDIClientDispose(client)
}
print("Virtual source ready")
fflush(stdout)
for i in 0..<3000 {
    var list = MIDIPacketList()
    let p = MIDIPacketListInit(&list)
    let bytes: [UInt8] = [0xb0, 74, UInt8(i % 128)]
    _ = MIDIPacketListAdd(&list, MemoryLayout<MIDIPacketList>.size, p, 0, bytes.count, bytes)
    precondition(MIDIReceived(source, &list) == 0)
    Thread.sleep(forTimeInterval: 0.02)
}
