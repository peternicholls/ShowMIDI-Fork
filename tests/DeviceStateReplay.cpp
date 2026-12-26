// SPDX-License-Identifier: GPL-3.0-or-later
// Build as a console test with ShowMIDI's generated JuceHeader and JUCE modules.
#include "../Source/DeviceState.h"
#include <cassert>
#include <memory>

int main()
{
    using namespace showmidi;
    auto state = std::make_unique<DeviceState>();
    MidiDisplayQueue queue;
    auto token = queue.attach();
    auto flush = [&] {
        const bool ok = queue.drain(token, [&](const DisplayEvent& e) { state->apply(e); });
        assert(ok);
    };
    for (int channel = 0; channel < 16; ++channel)
    {
        for (int status : {0x90, 0xb0, 0xe0, 0xa0, 0xd0})
        {
            const std::uint8_t data[] { static_cast<std::uint8_t>(status + channel), 60, 88 };
            queue.push(token, data, status == 0xd0 ? 2 : 3, 0, 1000 + channel);
        }
    }
    constexpr int messageSize = DisplayEvent::preview + 44;
    std::uint8_t sysex[messageSize] {0xf0};
    sysex[DisplayEvent::preview] = 57;
    sysex[messageSize - 1] = 0xf7;
    queue.push(token, sysex, messageSize, 0, 1020);
    const std::uint8_t start[] {0xfa};
    queue.push(token, start, 1, 0, 1021);
    flush();
    for (const auto& ch : state->channels_.channel_)
    {
        assert(ch.notes_.noteOn_[60].current_.value_ == 88);
        assert(ch.notes_.noteOn_[60].polyPressure_.current_.value_ == 88);
        assert(ch.controlChanges_.controlChange_[60].current_.value_ == 88);
        assert(ch.pitchBend_.current_.value_ == (88 << 7) + 60);
        assert(ch.channelPressure_.current_.value_ == 60);
    }
    assert(state->channels_.sysex_.length_ == messageSize - 2);
    assert(state->channels_.sysex_.data_[DisplayEvent::preview - 1] == 57);
    assert(state->channels_.clock_.timeStart_.toMilliseconds() == 1021);
    state->setPaused(true);
    const std::uint8_t off[] {0x80, 60, 40};
    queue.push(token, off, 3, 0, 1030);
    flush();
    assert(state->pausedChannels_.channel_[0].notes_.noteOff_[60].current_.value_ == 0);
    assert(state->channels_.channel_[0].notes_.noteOff_[60].current_.value_ == 40);
    state->resetChannelData();
    assert(state->channels_.sysex_.length_ == 0);
    assert(state->pausedChannels_.channel_[0].notes_.noteOn_[60].current_.value_ == 0);
}
