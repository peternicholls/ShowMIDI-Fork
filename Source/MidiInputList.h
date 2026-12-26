// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#if defined(__APPLE__)
#include <CoreMIDI/CoreMIDI.h>
#endif
#include <JuceHeader.h>

namespace showmidi
{
    // During hot removal CoreMIDI can still enumerate an endpoint for which
    // property reads already return paramErr. Keep the previous list for this
    // poll. JUCE still owns the external-device naming and ID conventions.
    inline bool readMidiInputs(juce::Array<juce::MidiDeviceInfo>& devices)
    {
#if JUCE_MAC
        const auto count = MIDIGetNumberOfSources();
        for (ItemCount i = 0; i < count; ++i)
        {
            const auto source = MIDIGetSource(i);
            SInt32 uid = 0;
            if (!source || MIDIObjectGetIntegerProperty(source, kMIDIPropertyUniqueID, &uid) == -50)
                return false;
        }
#endif
        devices = juce::MidiInput::getAvailableDevices();
        for (const auto& device : devices)
            if (device.identifier.isEmpty() || device.identifier == "<error>")
                return false;
        return true;
    }
}
