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
#include "PluginEditor.h"

#include "MainLayoutComponent.h"
#include "MidiDeviceComponent.h"
#include "PluginProcessor.h"
#include "PluginSettings.h"
#include "SettingsManager.h"
#include "SidebarComponent.h"
#include "UwynLookAndFeel.h"
#include "DpiScaling.h"
#include "LayoutConstants.h"

namespace showmidi
{
struct ShowMIDIPluginAudioProcessorEditor::Pimpl : public MultiTimer, public SettingsManager, public DeviceManager, private ChangeListener
{
    static constexpr int DEFAULT_EDITOR_HEIGHT = layout::DEFAULT_EDITOR_HEIGHT;
    
    enum Timers
    {
        RenderDevices = 1,
        GrabKeyboardFocus
    };
    
    Pimpl(ShowMIDIPluginAudioProcessorEditor* owner, ShowMIDIPluginAudioProcessor* p) :
    owner_(owner),
    audioProcessor_(p)
    {
        owner_->setLookAndFeel(&lookAndFeel_);
        
        midiDevice_ = std::make_unique<MidiDeviceComponent>(this, ProjectInfo::projectName, &p->displayQueue());
        layout_ = std::make_unique<MainLayoutComponent>(this, this, MainLayoutType::layoutPlugin, midiDevice_.get());
        
        owner_->setResizable(config::resizable, config::resizeCorner);
        owner_->getConstrainer()->setMinimumWidth(layout_->getSidebarWidth() + midiDevice_->getStandardWidth() + sm::scaled(showmidi::layout::SCROLLBAR_THICKNESS, *owner_));
        owner_->getConstrainer()->setMaximumWidth(owner_->getConstrainer()->getMaximumWidth());
        owner_->getConstrainer()->setMinimumHeight(sm::scaled(layout::MIN_EDITOR_HEIGHT, *owner_));
        
        midiDevice_->setBounds(0, 0, midiDevice_->getStandardWidth(), sm::scaled(DEFAULT_EDITOR_HEIGHT, *owner_));
        
        owner_->addAndMakeVisible(layout_.get());
        
        owner_->setSize(layout_->getWidth(), sm::scaled(DEFAULT_EDITOR_HEIGHT, *owner_));
        owner_->setWantsKeyboardFocus(true);
        
        startTimer(RenderDevices, config::renderIntervalMs);
        
        startTimer(GrabKeyboardFocus, config::focusRetryMs);
        audioProcessor_->addChangeListener(this);
#if SHOW_TEST_DATA
        togglePaused();
#endif
    }
    
    ~Pimpl()
    {
        commitThemePreview();
        audioProcessor_->removeChangeListener(this);
        stopTimer(RenderDevices);
        stopTimer(GrabKeyboardFocus);
        // Unregister sidebar listeners while their lists still exist.
        layout_.reset();
        midiDevice_.reset();
        owner_->setLookAndFeel(nullptr);
    }
    
    void handleIncomingMidiMessage(const MidiMessage& msg)
    {
        midiDevice_->handleIncomingMidiMessage(msg);
    }
    
    bool isPaused() override
    {
        return paused_;
    }
    
    void togglePaused() override
    {
        setPaused(!paused_);
        deviceListeners_.broadcastPauseChange(paused_);
    }
    
    Time getLastMidiActivity() override { return midiDevice_->getLastActivityTime(); }
    Time getLastMidiActivity(const String&) override { return getLastMidiActivity(); }

    void resetChannelData() override
    {
        midiDevice_->resetChannelData();
    }
    
    DeviceListeners& getDeviceListeners() override
    {
        return deviceListeners_;
    }
    
    void setPaused(bool paused)
    {
        paused_ = paused;
        
        midiDevice_->setPaused(paused);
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
    
    void renderDevices()
    {
        int height;
        if (owner_->getParentComponent())
        {
            height = owner_->getParentHeight();
        }
        else
        {
            height = owner_->getHeight();
        }
        midiDevice_->render();
        height = std::max(height, midiDevice_->getVisibleHeight());
        midiDevice_->setSize(midiDevice_->getStandardWidth(), height);
    }
    
    void paint(Graphics& g)
    {
        g.fillAll(audioProcessor_->getSettings().getTheme().colorSidebar);
    }
    
    void resized(int height)
    {
        layout_->setBounds(0, 0, owner_->getWidth(), height);
    }
    
    bool isPlugin() override
    {
        return true;
    }
    
    Component* getTopLevelComponent() override
    {
#if JUCE_IOS
        return owner_;
#else
        return nullptr;
#endif
    }
    
    Settings& getSettings() override
    {
        return audioProcessor_->getSettings();
    }
    
    void changeListenerCallback(ChangeBroadcaster*) override
    {
        owner_->repaint();
    }

    void applySettings() override
    {
        audioProcessor_->notifySettingsChanged();
        owner_->repaint();
    }
    
    void storeSettings() override
    {
        applySettings();
    }
    
    MidiDevicesListeners& getMidiDevicesListeners() override
    {
        return midiDevicesListeners_;
    }
    
    UwynLookAndFeel lookAndFeel_;
    
    ShowMIDIPluginAudioProcessorEditor* const owner_;
    ShowMIDIPluginAudioProcessor* const audioProcessor_;
    
    std::unique_ptr<MidiDeviceComponent> midiDevice_;
    std::unique_ptr<MainLayoutComponent> layout_;
    
    MidiDevicesListeners midiDevicesListeners_;
    
    bool paused_ { false };
    DeviceListeners deviceListeners_;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
};

ShowMIDIPluginAudioProcessorEditor::ShowMIDIPluginAudioProcessorEditor(ShowMIDIPluginAudioProcessor* p) : AudioProcessorEditor(p)
{
    // JUCE can synchronously call resized() while Pimpl configures the owner.
    pimpl_ = std::make_unique<Pimpl>(this, p);
}

ShowMIDIPluginAudioProcessorEditor::~ShowMIDIPluginAudioProcessorEditor() = default;

void ShowMIDIPluginAudioProcessorEditor::handleIncomingMidiMessage(const MidiMessage& m)   { pimpl_->handleIncomingMidiMessage(m); };

void ShowMIDIPluginAudioProcessorEditor::paint(Graphics& g)
{
    if (pimpl_.get())
    {
        pimpl_->paint(g);
    }
}

void ShowMIDIPluginAudioProcessorEditor::resized()
{
    if (pimpl_.get() && getHeight() > 0)
    {
        pimpl_->resized(getHeight());
    }
}

void ShowMIDIPluginAudioProcessorEditor::parentHierarchyChanged()
{
    AudioProcessorEditor::parentHierarchyChanged();
    // Window may have moved to different monitor with different DPI - recalculate layout
    if (pimpl_.get())
    {
        resized();
    }
}
}
