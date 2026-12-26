/*
 * This file is part of ShowMIDI.
 * Copyright (c) 2023 Uwyn LLC.  https://www.uwyn.com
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
#include "PortListComponent.h"
#include "DpiScaling.h"

#include "AboutComponent.h"
#include "MidiDeviceInfoComparator.h"
#include "MidiDevicesListener.h"
#include "PaintedButton.h"
#include "SettingsComponent.h"
#include "SidebarComponent.h"

namespace showmidi
{
    struct PortListComponent::Pimpl : public MouseListener, public MidiDevicesListener, public Timer
    {
        Pimpl(PortListComponent* owner, SettingsManager* manager, DeviceManager* deviceManager) :
            owner_(owner),
            manager_(manager),
            deviceManager_(deviceManager)
        {
            owner_->addMouseListener(this, false);
            manager_->getMidiDevicesListeners().add(this);

            // keeps the activity indicators moving
            refreshMidiDevices();
            startTimer(config::activityRefreshMs);
        }
        
        ~Pimpl()
        {
            stopTimer();
            manager_->getMidiDevicesListeners().remove(this);
            owner_->removeMouseListener(this);
        }
        
        void timerCallback() override
        {
            if (owner_->isShowing())
            {
                owner_->repaint();
            }
        }

        const int X_VISIBILITY = sm::scaled(sm::layout::PORTLIST_X_VISIBILITY);
        const int Y_VISIBILITY = sm::scaled(sm::layout::PORTLIST_Y_VISIBILITY);
        const int X_PORT = sm::scaled(sm::layout::PORTLIST_X_PORT);
        const int PORT_RIGHT_MARGIN = sm::scaled(sm::layout::PORTLIST_PORT_RIGHT_MARGIN);
        const int PORT_Y_SPACING = sm::scaled(sm::layout::PORTLIST_PORT_Y_SPACING);
        
        const int ACTIVITY_DOT_SIZE = sm::scaled(layout::ACTIVITY_DOT_SIZE);
        static constexpr int ACTIVITY_LIT_MILLIS = config::activityLitMs;

        void paint(Graphics& g)
        {
            auto& settings = manager_->getSettings();
            auto& theme = settings.getTheme();
            g.setFont(theme.fontLabel());
            
            auto hidden_svg = hiddenSvg_->createCopy();
            hidden_svg->replaceColour(Colours::black, theme.colorLabel);
            auto visible_svg = visibleSvg_->createCopy();
            visible_svg->replaceColour(Colours::black, theme.colorData);
            
            int y_offset = 0;
            
            const auto& devices = midiDevices_;
            const auto textInset = (PORT_Y_SPACING - theme.labelHeight()) / 2;
            const auto iconInset = textInset + Y_VISIBILITY;
            const auto now = Time::getCurrentTime();
            
            for (int i = 0; i < devices.size(); ++i)
            {
                auto info = devices[i];
                // one icon slot with three states: a pin for pinned devices
                // (always visible), otherwise the visible or hidden eye
                if (settings.isMidiDevicePinned(info.identifier))
                {
                    auto pin_x = (float)X_VISIBILITY + 4.0f;
                    auto pin_y = (float)y_offset + textInset + 1.0f;
                    g.setColour(theme.colorData);
                    g.fillEllipse(pin_x, pin_y, 8.0f, 8.0f);
                    g.fillRect(pin_x + 3.25f, pin_y + 8.0f, 1.5f, 6.0f);
                }
                else if (settings.isMidiDeviceVisible(info.identifier))
                {
                    g.setColour(theme.colorData);
                    visible_svg->drawAt(g, X_VISIBILITY, (float)y_offset + iconInset, 1.0);
                }
                else
                {
                    g.setColour(theme.colorLabel);
                    hidden_svg->drawAt(g, X_VISIBILITY, (float)y_offset + iconInset, 1.0);
                }
                auto reserved = PORT_RIGHT_MARGIN + ACTIVITY_DOT_SIZE + 4;
                g.drawText(info.name,
                           X_PORT, y_offset + textInset,
                           owner_->getWidth() - X_PORT - reserved, theme.labelHeight(),
                           Justification::centredLeft, true);
                
                // activity indicator at the right edge, also alive for
                // hidden devices; lit in the neutral data colour, dim on the
                // track colour when idle
                auto active = (now - deviceManager_->getLastMidiActivity(info.identifier)).inMilliseconds() < ACTIVITY_LIT_MILLIS;
                g.setColour(active ? theme.colorData : theme.colorTrack);
                g.fillEllipse((float)(owner_->getWidth() - PORT_RIGHT_MARGIN - ACTIVITY_DOT_SIZE),
                              (float)y_offset + textInset + (theme.labelHeight() - ACTIVITY_DOT_SIZE) / 2.0f,
                              (float)ACTIVITY_DOT_SIZE, (float)ACTIVITY_DOT_SIZE);

                y_offset += PORT_Y_SPACING;
            }
            
        }

        void refreshMidiDevices() override
        {
            Array<MidiDeviceInfo> devices;
            if (!readMidiInputs(devices)) return;
            MidiDeviceInfoComparator comparator;
            devices.sort(comparator);
            if (devices == midiDevices_) return;
            midiDevices_ = devices;
            lastHeight_ = midiDevices_.size() * PORT_Y_SPACING;
            owner_->setSize(owner_->getWidth(), lastHeight_);
            owner_->repaint();
        }

        void mouseUp(const MouseEvent& event) override
        {
            if (event.mouseWasDraggedSinceMouseDown())
            {
                return;
            }
            

            int port = event.getMouseDownY() / PORT_Y_SPACING;
            if (port >= 0 && port < midiDevices_.size())
            {
                auto port_info = midiDevices_[port];
                auto& settings = manager_->getSettings();
                if (event.mods.isRightButtonDown() || event.mods.isCommandDown() || event.mods.isCtrlDown())
                {
                    // right or cmd/ctrl click pins a device, exempting it from
                    // auto-hiding; a pinned device is always visible
                    auto pinned = !settings.isMidiDevicePinned(port_info.identifier);
                    settings.setMidiDevicePinned(port_info.identifier, pinned);
                    if (pinned)
                    {
                        settings.setMidiDeviceVisible(port_info.identifier, true);
                    }
                }
                else
                {
                    auto visible = !settings.isMidiDeviceVisible(port_info.identifier);
                    if (event.mods.isAltDown())
                    {
                        for (auto device : midiDevices_)
                        {
                            settings.setMidiDeviceVisible(device.identifier, visible);
                            if (!visible)
                            {
                                settings.setMidiDevicePinned(device.identifier, false);
                            }
                        }
                    }
                    else
                    {
                        settings.setMidiDeviceVisible(port_info.identifier, visible);
                        if (!visible)
                        {
                            settings.setMidiDevicePinned(port_info.identifier, false);
                        }
                    }
                }
                owner_->repaint();
            }
        }

        int getVisibleHeight() const
        {
            return lastHeight_;
        }

        String getTooltip()
        {

            auto pos = owner_->getMouseXYRelative();
            int port = pos.getY() / PORT_Y_SPACING;
            if (port < 0 || port >= midiDevices_.size())
            {
                return {};
            }

            // only offer the full name when it doesn't fit the row
            auto& settings = manager_->getSettings();
            auto& theme = settings.getTheme();
            auto name = midiDevices_[port].name;
            auto available = owner_->getWidth() - X_PORT - PORT_RIGHT_MARGIN - ACTIVITY_DOT_SIZE - 4;
           #if JUCE_MAJOR_VERSION >= 8
            if (GlyphArrangement::getStringWidthInt(theme.fontLabel(), name) <= available)
           #else
            if (theme.fontLabel().getStringWidth(name) <= available)
           #endif
            {
                return {};
            }
            return name;
        }

        PortListComponent* const owner_;
        SettingsManager* const manager_;
        DeviceManager* const deviceManager_;
        
        Array<MidiDeviceInfo> midiDevices_;

        std::unique_ptr<Drawable> hiddenSvg_ = Drawable::createFromImageData(BinaryData::hidden_svg, BinaryData::hidden_svgSize);
        std::unique_ptr<Drawable> visibleSvg_ = Drawable::createFromImageData(BinaryData::visible_svg, BinaryData::visible_svgSize);
        
        int lastHeight_ { 0 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
    };
    
    PortListComponent::PortListComponent(SettingsManager* m, DeviceManager* d) : pimpl_(new Pimpl(this, m, d)) {}
    PortListComponent::~PortListComponent() = default;
    
    int PortListComponent::getVisibleHeight() const   { return pimpl_->getVisibleHeight(); }

    void PortListComponent::paint(Graphics& g) { pimpl_->paint(g); }
    String PortListComponent::getTooltip() { return pimpl_->getTooltip(); }
}
