// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <JuceHeader.h>
#include <memory>

namespace showmidi
{
// Owns one standalone input. Destruction finishes callbacks before releasing
// the listener. On macOS, a source port can be disposed after source removal
// without disconnecting an invalid endpoint.
class StandaloneMidiInput
{
public:
    static std::unique_ptr<StandaloneMidiInput> open(const juce::String&, juce::MidiInputCallback&);
    ~StandaloneMidiInput();
    bool consumeInputLoss() noexcept;
    StandaloneMidiInput(const StandaloneMidiInput&) = delete;
    StandaloneMidiInput& operator=(const StandaloneMidiInput&) = delete;

private:
    StandaloneMidiInput();
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
