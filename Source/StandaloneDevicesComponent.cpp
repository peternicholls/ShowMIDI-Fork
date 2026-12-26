/*
 * This file is part of ShowMIDI.
 * Copyright (command) 2023 Uwyn LLC.  https://www.uwyn.com
 *
 * ShowMIDI is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * ShowMIDI is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */
#include "MidiInputList.h"
#include "StandaloneDevicesComponent.h"

#include "MidiDeviceComponent.h"
#include "MidiDeviceInfoComparator.h"
#include "MidiDevicesListener.h"
#include "ShowMidiApplication.h"
#include "DpiScaling.h"

namespace showmidi
{
struct StandaloneDevicesComponent::Pimpl : public MultiTimer, public MidiDevicesListener, private AsyncUpdater
{
    enum Timers
    {
        RenderDevices = 1,
        GrabKeyboardFocus
    };
    
    Pimpl(StandaloneDevicesComponent* owner) : owner_(owner)
    {
        SMApp.getMidiDevicesListeners().add(this);
        
        refreshMidiDevices();
        
        startTimer(RenderDevices, config::renderIntervalMs);
        
        startTimer(GrabKeyboardFocus, config::focusRetryMs);
#if SHOW_TEST_DATA
        togglePaused();
#endif
    }
    
    ~Pimpl()
    {
        cancelPendingUpdate();
        SMApp.getMidiDevicesListeners().remove(this);
        
        stopTimer(RenderDevices);
        stopTimer(GrabKeyboardFocus);
        
        {
            ScopedLock g(midiDevicesLock_);
            for (HashMap<const String, MidiDeviceComponent*>::Iterator i(midiDevices_); i.next();)
            {
                owner_->removeChildComponent(i.getValue());
                delete i.getValue();
            }
        }
    }
    
    void paint(Graphics& g)
    {
        auto& theme = SMApp.getSettings().getTheme();
        g.fillAll(theme.colorSidebar);
        
        {
            ScopedLock guard(midiDevicesLock_);
            if (shown_.isEmpty())
            {
                g.setColour(theme.colorBackground);
                g.fillRect(Rectangle<int>(showmidi::layout::MIDI_DEVICE_SPACING, 0, getStandardWidth(), owner_->getHeight()));
                
                g.setFont(theme.fontLabel());
                g.setColour(theme.colorData);
                
                g.drawMultiLineText(SMApp.getSettings().isAutoHideInactiveDevices() && !known_.isEmpty()
                                    ? "No active MIDI devices. Send MIDI to a visible port or pin it in the sidebar."
                                    : "No MIDI devices are visible.\n\n"
                                    "Either no devices are connected, or all connected devices are hidden in the settings.",
                                    showmidi::layout::MIDI_DEVICE_SPACING + sm::scaled(layout::EMPTY_MARGIN),
                                    sm::scaled(layout::EMPTY_TOP), getStandardWidth() - sm::scaled(2 * layout::EMPTY_MARGIN));
            }
        }
    }
    
    bool isPaused()
    {
        return paused_;
    }
    
    void togglePaused()
    {
        setPaused(!paused_);
        deviceListeners_.broadcastPauseChange(paused_);
    }
    
    void resetChannelData()
    {
        ScopedLock g(midiDevicesLock_);
        for (HashMap<const String, MidiDeviceComponent*>::Iterator i(midiDevices_); i.next();)
        {
            i.getValue()->resetChannelData();
        }
    }
    
    DeviceListeners& getDeviceListeners()
    {
        return deviceListeners_;
    }
    
    void setPaused(bool paused)
    {
        SMApp.setWindowTitle(String(ProjectInfo::projectName) + (paused ? " (paused)" : ""));
        paused_ = paused;
        
        ScopedLock g(midiDevicesLock_);
        for (HashMap<const String, MidiDeviceComponent*>::Iterator i(midiDevices_); i.next();)
        {
            i.getValue()->setPaused(paused);
        }
    }
    
    void timerCallback(int timerID) override
    {
        switch (timerID)
        {
            case RenderDevices:
            {
                renderDevices();
                break;
            }
                
            case GrabKeyboardFocus:
            {
                if (owner_->isVisible())
                {
                    owner_->grabKeyboardFocus();
                    stopTimer(GrabKeyboardFocus);
                }
                break;
            }
        }
    }
    
    void renderDevices(bool refreshLayout = false)
    {
        ScopedLock guard(midiDevicesLock_);
        auto& settings = SMApp.getSettings();
        const auto now = Time::getCurrentTime();
        const auto autoHide = settings.isAutoHideInactiveDevices();
        const auto timeout = settings.getTimeoutDelay();
        StringArray next;
        int height = owner_->getParentHeight();
        for (const auto& info : known_)
        {
            const auto& id = info.identifier;
            auto* device = midiDevices_[id];
            // Drain even while hidden, otherwise an idle device could never reappear.
            device->render();
            if (!settings.isMidiDeviceVisible(id)) continue;
            const auto last = device->getLastActivityTime();
            if (autoHide && !settings.isMidiDevicePinned(id)
                && !config::activeColumn(last.toMilliseconds(), now.toMilliseconds(), timeout)) continue;
            next.add(id);
            height = std::max(height, device->getVisibleHeight());
        }

        const auto width = getStandardWidth();
        const auto step = width + layout::MIDI_DEVICE_SPACING;
        if (refreshLayout || next != shown_)
        {
            for (const auto& id : shown_)
                if (!next.contains(id))
                    if (auto* device = midiDevices_[id]) owner_->removeChildComponent(device);
            const bool countChanged = shown_.size() != next.size();
            shown_ = next;
            int x = layout::MIDI_DEVICE_SPACING;
            for (const auto& id : shown_)
            {
                auto* device = midiDevices_[id];
                device->setBounds(x, 0, width, height);
                owner_->addAndMakeVisible(device);
                x += step;
            }
            owner_->repaint();
            if (countChanged) triggerAsyncUpdate();
        }
        owner_->setSize(std::max(owner_->getParentWidth(), shown_.size() * step), height);
        for (const auto& id : shown_) midiDevices_[id]->setSize(width, height);
    }

    void refreshMidiDevices() override
    {
        Array<MidiDeviceInfo> devices;
        if (!readMidiInputs(devices)) return;
        MidiDeviceInfoComparator comparator;
        devices.sort(comparator);
        ScopedLock guard(midiDevicesLock_);
        for (const auto& old : known_)
        {
            if (devices.contains(old)) continue;
            delete midiDevices_[old.identifier];
            midiDevices_.remove(old.identifier);
        }
        const bool changed = devices != known_;
        known_ = devices;
        for (const auto& info : known_)
        {
            if (auto* existing = midiDevices_[info.identifier])
                existing->retryInput();
            else
            {
                auto* device = new MidiDeviceComponent(&SMApp, info);
                device->setPaused(paused_);
                midiDevices_.set(info.identifier, device);
            }
        }
        if (changed)
        {
            renderDevices(true);
            owner_->repaint();
        }
    }

    void handleAsyncUpdate() override
    {
        // Only a change to the visible columns should override a manual resize.
        const auto columns = std::clamp(shown_.size(), config::minVisibleDevices, config::maxVisibleDevices);
        const auto width = (getStandardWidth() + layout::MIDI_DEVICE_SPACING) * columns;
        SMApp.setWindowWidthForMainLayout(width + layout::MIDI_DEVICE_SPACING + sm::scaled(layout::SCROLLBAR_THICKNESS));
    }

    int getStandardWidth() const { return sm::getStandardWidth(*owner_); }

    StandaloneDevicesComponent* const owner_;
    
    HashMap<const String, MidiDeviceComponent*> midiDevices_;
    Array<MidiDeviceInfo> known_;
    StringArray shown_;
    CriticalSection midiDevicesLock_;
    
    bool paused_ { false };
    DeviceListeners deviceListeners_;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
};

StandaloneDevicesComponent::StandaloneDevicesComponent() : pimpl_(new Pimpl(this)) {}
StandaloneDevicesComponent::~StandaloneDevicesComponent() = default;

void StandaloneDevicesComponent::paint(Graphics& g)                 { pimpl_->paint(g); }
bool StandaloneDevicesComponent::isPaused()                         { return pimpl_->isPaused(); }
void StandaloneDevicesComponent::togglePaused()                     { pimpl_->togglePaused(); }
DeviceListeners& StandaloneDevicesComponent::getDeviceListeners()   { return pimpl_->getDeviceListeners(); }
void StandaloneDevicesComponent::resetChannelData()                 { pimpl_->resetChannelData(); }
Time StandaloneDevicesComponent::getLastMidiActivity()
{
    Time latest;
    for (const auto& info : pimpl_->known_)
        latest = std::max(latest, getLastMidiActivity(info.identifier));
    return latest;
}

Time StandaloneDevicesComponent::getLastMidiActivity(const String& id)
{
    auto* device = pimpl_->midiDevices_[id];
    return device ? device->getLastActivityTime() : Time();
}
}
