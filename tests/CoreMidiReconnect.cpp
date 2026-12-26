// SPDX-License-Identifier: GPL-3.0-or-later
#include <CoreMIDI/CoreMIDI.h>
#include "StandaloneMidiInput.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <string>

namespace
{
struct Counter : juce::MidiInputCallback
{
    std::atomic<int> notesOn {0}, notesOff {0}, cc {0}, bend {0}, pressure {0};
    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override
    {
        if (m.isNoteOn()) ++notesOn;
        else if (m.isNoteOff()) ++notesOff;
        else if (m.isController()) ++cc;
        else if (m.isPitchWheel()) ++bend;
        else if (m.isChannelPressure()) ++pressure;
    }
};
}

int main(int argc, char** argv)
{
    using namespace std::chrono_literals;
    if (argc > 1 && std::string(argv[1]) == "--physical-idle")
    {
        const auto devices = juce::MidiInput::getAvailableDevices();
        bool ok = !devices.isEmpty();
        for (const auto& device : devices)
        {
            std::printf("idle device %s id=%s\n", device.name.toRawUTF8(), device.identifier.toRawUTF8());
            Counter counter;
            for (int i = 0; i < 5; ++i)
            {
                auto input = showmidi::StandaloneMidiInput::open(device.identifier, counter);
                if (!input) { ok = false; break; }
                std::this_thread::sleep_for(100ms);
                input.reset();
                std::this_thread::sleep_for(100ms);
            }
            std::printf("idle observed on=%d off=%d cc=%d bend=%d pressure=%d\n",
                        counter.notesOn.load(), counter.notesOff.load(), counter.cc.load(),
                        counter.bend.load(), counter.pressure.load());
        }
        return ok ? 0 : 1;
    }
    MIDIClientRef client = 0;
    if (MIDIClientCreate(CFSTR("ShowMIDI reconnect test"), nullptr, nullptr, &client) != noErr) return 1;
    bool passed = true;
    for (int cycle = 0; cycle < 5; ++cycle)
    {
        MIDIEndpointRef source = 0;
        MIDIUniqueID id = 0;
        if (MIDISourceCreate(client, CFSTR("ShowMIDI reconnect test source"), &source) != noErr
            || MIDIObjectGetIntegerProperty(source, kMIDIPropertyUniqueID, &id) != noErr)
        {
            passed = false;
            break;
        }
        Counter counter;
        auto input = showmidi::StandaloneMidiInput::open(juce::String(id), counter);
        if (!input) { MIDIEndpointDispose(source); passed = false; break; }
        std::this_thread::sleep_for(100ms);
        const UInt8 data[] = {0x90, 60, 100, 0xb0, 74, 110, 0xe0, 0, 64, 0xd0, 70, 0x80, 60, 0};
        MIDIPacketList packets {};
        auto* packet = MIDIPacketListInit(&packets);
        if (!MIDIPacketListAdd(&packets, sizeof(packets), packet, 0, sizeof(data), data))
        {
            MIDIEndpointDispose(source); passed = false; break;
        }
        for (int i = 0; i < 1000; ++i)
        {
            if (MIDIReceived(source, &packets) != noErr) passed = false;
            std::this_thread::sleep_for(1ms);
        }
        for (int wait = 0; wait < 100 && counter.notesOff.load() < 1000; ++wait)
            std::this_thread::sleep_for(10ms);
        // Deliberately remove the source before closing the input.
        if (MIDIEndpointDispose(source) != noErr) passed = false;
        input.reset();
        std::printf("cycle %d on=%d off=%d cc=%d bend=%d pressure=%d\n", cycle + 1,
                    counter.notesOn.load(), counter.notesOff.load(), counter.cc.load(),
                    counter.bend.load(), counter.pressure.load());
        if (counter.notesOn != 1000 || counter.notesOff != 1000 || counter.cc != 1000
            || counter.bend != 1000 || counter.pressure != 1000) passed = false;
        std::this_thread::sleep_for(100ms);
    }
    MIDIClientDispose(client);
    return passed ? 0 : 1;
}
