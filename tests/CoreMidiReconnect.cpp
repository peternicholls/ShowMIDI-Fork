// SPDX-License-Identifier: GPL-3.0-or-later
#include <CoreMIDI/CoreMIDI.h>
#include <mach/mach_time.h>
#include "StandaloneMidiInput.h"
#include "MidiInputList.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <string>

namespace
{
struct Counter : juce::MidiInputCallback
{
    std::atomic<int> notesOn {0}, notesOff {0}, cc {0}, bend {0}, pressure {0}, sysex {0}, timeErrors {0};
    std::atomic<std::uint64_t> digest {1469598103934665603ULL};
    double previousTime = 0; // one CoreMIDI callback thread per input

    void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& m) override
    {
        const auto time = m.getTimeStamp();
        if (time <= 0 || time < previousTime) ++timeErrors;
        previousTime = time;
        auto hash = digest.load();
        hash = (hash ^ static_cast<std::uint64_t>(m.getRawDataSize())) * 1099511628211ULL;
        for (int i = 0; i < m.getRawDataSize(); ++i)
            hash = (hash ^ m.getRawData()[i]) * 1099511628211ULL;
        digest.store(hash);
        if (m.isSysEx()) ++sysex;
        else if (m.isNoteOn()) ++notesOn;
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
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && std::string(argv[1]) == "--physical-idle")
    {
        juce::Array<juce::MidiDeviceInfo> devices;
        if (!showmidi::readMidiInputs(devices)) return 1;
        bool ok = true;
        int tested = 0;
        for (const auto& device : devices)
        {
            MIDIObjectRef source = 0;
            MIDIObjectType type = kMIDIObjectType_Other;
            MIDIEntityRef entity = 0;
            const auto uid = device.identifier.getIntValue();
            if (juce::String(uid) != device.identifier
                || MIDIObjectFindByUniqueID(uid, &source, &type) != noErr
                || type != kMIDIObjectType_Source
                || MIDIEndpointGetEntity(source, &entity) != noErr || !entity) continue;
            ++tested;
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
        if (!tested) { std::puts("No entity-backed source available"); return 77; }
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
        Counter baseline;
        auto reference = juce::MidiInput::openDevice(juce::String(id), &baseline);
        auto input = showmidi::StandaloneMidiInput::open(juce::String(id), counter);
        if (!input || !reference) { MIDIEndpointDispose(source); passed = false; break; }
        reference->start();
        std::this_thread::sleep_for(100ms);
        const UInt8 data[] = {0x90, 60, 100, 0xb0, 74, 110, 0xe0, 0, 64, 0xd0, 70, 0x80, 60, 0};
        MIDIPacketList packets {};
        auto* packet = MIDIPacketListInit(&packets);
        const auto hostTime = mach_absolute_time();
        packet = MIDIPacketListAdd(&packets, sizeof(packets), packet, hostTime, 6, data);
        if (!packet || !MIDIPacketListAdd(&packets, sizeof(packets), packet, hostTime + 1, sizeof(data) - 6, data + 6))
        {
            MIDIEndpointDispose(source); passed = false; break;
        }
        for (int i = 0; i < 1000; ++i)
        {
            if (MIDIReceived(source, &packets) != noErr) passed = false;
            std::this_thread::sleep_for(1ms);
        }
        // Send a SysEx message over three separate packet lists.
        const UInt8 fragments[][4] = {{0xf0, 1, 2, 3}, {4, 5, 6, 7}, {8, 9, 10, 0xf7}};
        for (const auto& fragment : fragments)
        {
            MIDIPacketList part {};
            auto* p = MIDIPacketListInit(&part);
            if (!MIDIPacketListAdd(&part, sizeof(part), p, 0, sizeof(fragment), fragment)
                || MIDIReceived(source, &part) != noErr) passed = false;
            std::this_thread::sleep_for(2ms);
        }
        for (int wait = 0; wait < 100 && (counter.sysex.load() < 1 || baseline.sysex.load() < 1); ++wait)
            std::this_thread::sleep_for(10ms);
        reference->stop();
        reference.reset(); // JUCE reference closes while its source is still valid.
        if (counter.sysex != 1 || baseline.sysex != 1 || counter.timeErrors != 0
            || baseline.timeErrors != 0 || counter.digest != baseline.digest) passed = false;
        std::printf("comparison sysex=%d/%d timestamps_errors=%d/%d byte_digest_equal=%d\n",
                    counter.sysex.load(), baseline.sysex.load(), counter.timeErrors.load(),
                    baseline.timeErrors.load(), int(counter.digest == baseline.digest));
        // Deliberately remove the source before closing the input.
        if (MIDIEndpointDispose(source) != noErr) passed = false;
        input.reset();
        bool removed = false;
        for (int poll = 0; poll < 50 && !removed; ++poll)
        {
            juce::Array<juce::MidiDeviceInfo> devices;
            if (showmidi::readMidiInputs(devices))
            {
                removed = true;
                for (const auto& device : devices)
                    if (device.identifier == juce::String(id)) removed = false;
            }
            if (!removed) std::this_thread::sleep_for(10ms);
        }
        if (!removed) { std::puts("stale source"); passed = false; }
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
