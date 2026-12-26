// SPDX-License-Identifier: GPL-3.0-or-later
#include "Settings.h"

#if JUCE_MAC
#include <juce_audio_basics/midi/juce_MidiDataConcatenator.h>
#include <atomic>
#include <thread>
#endif

namespace showmidi
{
struct StandaloneMidiInput::Impl
{
    std::unique_ptr<juce::MidiInput> juceInput;
#if JUCE_MAC
    struct Receiver
    {
        explicit Receiver(juce::MidiInputCallback& cb) : callback(&cb) {}
        std::atomic<juce::MidiInputCallback*> callback;
        std::atomic<unsigned> readers { 0 };
        std::atomic<bool> closing { false };
        std::atomic_flag processing = ATOMIC_FLAG_INIT;
        std::atomic<unsigned> concurrentPackets { 0 };
        std::atomic<bool> resetParser { false };
        juce::MidiDataConcatenator parser { config::parserInitialBytes };

        void handle(const MIDIPacketList* packets)
        {
            readers.fetch_add(1);
            if (closing.load())
            {
                readers.fetch_sub(1);
                return;
            }
            // CoreMIDI delivers one port's packets serially. Guard the parser
            // against reentry without waiting on the MIDI thread.
            if (processing.test_and_set(std::memory_order_acquire))
            {
                concurrentPackets.fetch_add(1, std::memory_order_relaxed);
                resetParser.store(true);
                readers.fetch_sub(1);
                return;
            }
            if (resetParser.exchange(false)) parser.reset();
            const auto time = juce::Time::getMillisecondCounterHiRes() * 0.001;
            auto* packet = &packets->packet[0];
            for (UInt32 i = 0; i < packets->numPackets; ++i)
            {
                parser.pushMidiData(packet->data, packet->length, time, static_cast<juce::MidiInput*>(nullptr), *this);
                packet = MIDIPacketNext(packet);
            }
            processing.clear(std::memory_order_release);
            readers.fetch_sub(1);
        }
        void handlePartialSysexMessage(juce::MidiInput* input, const juce::uint8* data, int size, double time)
        {
            callback.load()->handlePartialSysexMessage(input, data, size, time);
        }
        void handleIncomingMidiMessage(juce::MidiInput*, const juce::MidiMessage& message)
        {
            callback.load()->handleIncomingMidiMessage(nullptr, message);
        }
    };
    MIDIClientRef client = 0;
    MIDIPortRef port = 0;
    std::shared_ptr<Receiver> receiver;

    bool openNative(const juce::String& identifier, juce::MidiInputCallback& callback, bool& matched)
    {
        // JUCE can use the endpoint unique ID for sources. Other IDs
        // may describe external devices or connections, so retain JUCE's
        // device matching for those.
        const auto uid = static_cast<MIDIUniqueID>(identifier.getIntValue());
        if (uid == 0 || juce::String(uid) != identifier) return false;
        MIDIObjectRef source = 0;
        MIDIObjectType type = kMIDIObjectType_Other;
        if (MIDIObjectFindByUniqueID(uid, &source, &type) != noErr || type != kMIDIObjectType_Source)
            return false;
        matched = true;
        if (MIDIClientCreate(CFSTR("ShowMIDI input"), nullptr, nullptr, &client) != noErr)
            return false;
        receiver = std::make_shared<Receiver>(callback);
        const auto state = receiver;
        // The packet API preserves MIDI 1 byte streams and SysEx framing.
        // CoreMIDI retains the block while the port is open.
        if (MIDIInputPortCreateWithBlock(client, CFSTR("ShowMIDI input"), &port,
                ^(const MIDIPacketList* packets, void*) { state->handle(packets); }) != noErr)
            return false;
        return MIDIPortConnectSource(port, static_cast<MIDIEndpointRef>(source), nullptr) == noErr;
    }
    void closeNative()
    {
        if (receiver)
        {
            receiver->closing.store(true);
            // Only the message thread waits. A reader that sees closing never
            // touches the callback, including readers arriving after this loop.
            while (receiver->readers.load() != 0) std::this_thread::yield();
        }
        // Disposing the port also disconnects its sources. The endpoint may
        // already be gone, making MIDIPortDisconnectSource return -50.
        if (port != 0) { MIDIPortDispose(port); port = 0; }
        if (client != 0) { MIDIClientDispose(client); client = 0; }
        receiver.reset();
    }
#endif
    ~Impl()
    {
#if JUCE_MAC
        closeNative();
#endif
        if (juceInput) juceInput->stop();
    }
};

StandaloneMidiInput::StandaloneMidiInput() : impl(std::make_unique<Impl>()) {}
StandaloneMidiInput::~StandaloneMidiInput() = default;

bool StandaloneMidiInput::consumeInputLoss() noexcept
{
#if JUCE_MAC
    return impl->receiver && impl->receiver->concurrentPackets.exchange(0) != 0;
#else
    return false;
#endif
}

std::unique_ptr<StandaloneMidiInput> StandaloneMidiInput::open(const juce::String& id, juce::MidiInputCallback& callback)
{
    auto input = std::unique_ptr<StandaloneMidiInput>(new StandaloneMidiInput());
#if JUCE_MAC
    bool matched = false;
    if (input->impl->openNative(id, callback, matched)) return input;
    input->impl->closeNative();
    if (matched) return {};
#endif
    input->impl->juceInput = juce::MidiInput::openDevice(id, &callback);
    if (!input->impl->juceInput) return {};
    input->impl->juceInput->start();
    return input;
}
}
