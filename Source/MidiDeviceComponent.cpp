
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

/**
 * @file MidiDeviceComponent.cpp
 * @brief Renders and manages the MIDI device display for ShowMIDI.
 *
 * Displays live MIDI channel activity, controls, and system messages in a single DPI-aware view.
 */

#if defined(__APPLE__)
#include <CoreMIDI/CoreMIDI.h>
#endif
#include "MidiDeviceComponent.h"
#include "DeviceState.h"
#include "StandaloneMidiInput.h"
#include "StandaloneMidiInput.inc"
#include "DpiScaling.h"
#include "LayoutConstants.h"
#include "DeviceLayout.h"

namespace showmidi
{
enum ParamType
{
    PARAM_HRCC,
    PARAM_RPN,
    PARAM_NRPN
};

struct DevicePainter
{
    const DeviceState& model;
    MidiDeviceComponent* owner_;
    SettingsManager* settingsManager_;
    Theme& theme_;
    std::vector<int> channelOrder_;
    int lastHeight_ { 0 };
    static constexpr int RENDER_TIME_UNIT_MS = graphUnitMs;

    /** Layout constants aliases */
    static constexpr int WIDTH_SEPARATOR = showmidi::layout::WIDTH_SEPARATOR;
    static constexpr int X_MID = showmidi::layout::X_MID;
    static constexpr int X_PORT = showmidi::layout::X_PORT;
    static constexpr int Y_PORT = showmidi::layout::Y_PORT;
    static constexpr int X_CLOCK = showmidi::layout::X_CLOCK;
    static constexpr int Y_CLOCK = showmidi::layout::Y_CLOCK;
    static constexpr int X_CLOCK_BPM = showmidi::layout::X_CLOCK_BPM;
    static constexpr int Y_CLOCK_PADDING = showmidi::layout::Y_CLOCK_PADDING;
    static constexpr int X_SYSEX = showmidi::layout::X_SYSEX;
    static constexpr int Y_SYSEX = showmidi::layout::Y_SYSEX;
    static constexpr int X_SYSEX_LENGTH = showmidi::layout::X_SYSEX_LENGTH;
    static constexpr int Y_SYSEX_PADDING = showmidi::layout::Y_SYSEX_PADDING;
    static constexpr int X_SYSEX_DATA = showmidi::layout::X_SYSEX_DATA;
    static constexpr int X_SYSEX_DATA_WIDTH = showmidi::layout::X_SYSEX_DATA_WIDTH;
    static constexpr int X_CHANNEL = showmidi::layout::X_CHANNEL;
    static constexpr int X_CHANNEL_MPE = showmidi::layout::X_CHANNEL_MPE;
    static constexpr int X_CHANNEL_MPE_TYPE = showmidi::layout::X_CHANNEL_MPE_TYPE;
    static constexpr int Y_CHANNEL = showmidi::layout::Y_CHANNEL;
    static constexpr int Y_CHANNEL_MARGIN = showmidi::layout::Y_CHANNEL_MARGIN;
    static constexpr int Y_CHANNEL_PADDING = showmidi::layout::Y_CHANNEL_PADDING;
    static constexpr int X_SEPARATOR = showmidi::layout::X_SEPARATOR;
    static constexpr int Y_SEPARATOR = showmidi::layout::Y_SEPARATOR;
    static constexpr int HEIGHT_SEPARATOR = showmidi::layout::HEIGHT_SEPARATOR;
    static constexpr int HEIGHT_INDICATOR = showmidi::layout::HEIGHT_INDICATOR;
    static constexpr int X_PRGM = showmidi::layout::X_PRGM;
    static constexpr int X_PB = showmidi::layout::X_PB;
    static constexpr int Y_PB = showmidi::layout::Y_PB;
    static constexpr int X_PB_DATA = showmidi::layout::X_PB_DATA;
    static constexpr int X_PARAM = showmidi::layout::X_PARAM;
    static constexpr int Y_PARAM = showmidi::layout::Y_PARAM;
    static constexpr int X_PARAM_DATA = showmidi::layout::X_PARAM_DATA;
    static constexpr int X_NOTE = showmidi::layout::X_NOTE;
    static constexpr int Y_NOTE = showmidi::layout::Y_NOTE;
    static constexpr int X_ON_OFF = showmidi::layout::X_ON_OFF;
    static constexpr int X_NOTE_DATA = showmidi::layout::X_NOTE_DATA;
    static constexpr int X_PP = showmidi::layout::X_PP;
    static constexpr int Y_PP = showmidi::layout::Y_PP;
    static constexpr int X_PP_DATA = showmidi::layout::X_PP_DATA;
    static constexpr int X_CC = showmidi::layout::X_CC;
    static constexpr int Y_CC = showmidi::layout::Y_CC;
    static constexpr int X_CC_DATA = showmidi::layout::X_CC_DATA;
    
    
    struct ChannelPaintState
    {
        Time time_;
        int offset_ { 0 };
        DeviceLayout layout;
        Font labelFont;
        Font dataFont;
        int labelHeight = static_cast<int>(labelFont.getHeight());
        int dataHeight = static_cast<int>(dataFont.getHeight());
    };
    
    static void drawRowText(Graphics& g, const String& text, int x, int y, int width, int height, Justification alignment)
    {
        if (width > 0 && height > 0 && g.clipRegionIntersects({x, y, width, height}))
            g.drawText(text, x, y, width, height, alignment);
    }

    /** Main paint routine for the MIDI device view. */
    void paint(Graphics& g, const MidiDeviceInfo& deviceInfo_, bool hasInput)
    {
        g.fillAll(theme_.colorBackground);
        
        auto t = Time::getCurrentTime();
        auto channels = &model.channels_;
        if (model.paused_)
        {
            t = model.pausedTime_;
            channels = &model.pausedChannels_;
        }
        
        // draw the data for each channel
        ChannelPaintState state { t, 0, { sm::dpiScale(), owner_->getWidth() },
                                  theme_.fontLabel(), theme_.fontData() };
        
        // draw MIDI port name
        auto port_name = deviceInfo_.name;
        if (!hasInput)
        {
            port_name = port_name + String(model.paused_ ? " (paused)": "");
        }
        g.setFont(state.labelFont);
        g.setColour(theme_.colorData);
        drawRowText(g, port_name,
                   state.layout.x(X_PORT), Y_PORT,
                   state.layout.rowWidthFrom(X_PORT), state.labelHeight,
                   Justification::centredLeft);
        
        state.offset_ = Y_PORT + state.labelHeight;
        
        paintClock(g, state, channels->clock_);
        
        if (!isExpired(t, channels->sysex_.time_)) {
            paintSysex(g, state, channels->sysex_);
        }
        
        for (auto channel_index = 0; channel_index < 16; ++channel_index)
        {
            auto& channel_messages = channels->channel_[channel_index];
            if (isExpired(t, channel_messages.time_))
            {
                auto existing = std::find(channelOrder_.begin(), channelOrder_.end(), channel_index);
                if (existing != channelOrder_.end())
                {
                    channelOrder_.erase(existing);
                }
            }
            else {
                auto existing = std::find(channelOrder_.begin(), channelOrder_.end(), channel_index);
                if (existing == channelOrder_.end())
                {
                    channelOrder_.insert(channelOrder_.begin(), channel_index);
                }
            }
            
        }
        
        for (auto channel_index : channelOrder_)
        {
            auto& channel_messages = channels->channel_[channel_index];
            
            paintChannelHeader(g, state, channel_messages);
            
            paintProgramChange(g, state, channel_messages);
            state.offset_ = paintPitchBend(g, state, channel_messages);
            state.offset_ = paintParameters(g, state, PARAM_HRCC, channel_messages.hrccs_);
            state.offset_ = paintParameters(g, state, PARAM_RPN, channel_messages.rpns_);
            state.offset_ = paintParameters(g, state, PARAM_NRPN, channel_messages.nrpns_);
            int notes_bottom = paintNotes(g, state, channel_messages);
            if (state.layout.stackControllers())
                state.offset_ = std::max(state.offset_, notes_bottom);
            int control_changes_bottom = paintControlChanges(g, state, channel_messages);
            
            state.offset_ = std::max(state.offset_, std::max(notes_bottom, control_changes_bottom));
            
            state.offset_ += Y_CHANNEL_MARGIN;
        }
        
        lastHeight_ = state.offset_;
    }
    
    int getVisibleHeight() const
    {
        return lastHeight_;
    }
    
    void drawHeaderLine(Graphics& g, const DeviceLayout& metrics, int y)
    {
        g.setColour(theme_.colorSeparator);
        if (metrics.headerWidth() > 0)
            g.drawRect(metrics.x(metrics.headerLeft()), y, metrics.headerWidth(), HEIGHT_SEPARATOR);
    }

    void paintClock(Graphics& g, ChannelPaintState& state, const Clock& clock)
    {
        auto show_bpm = !isExpired(state.time_, clock.timeBpm_);
        auto show_start = !isExpired(state.time_, clock.timeStart_);
        auto show_continue = !isExpired(state.time_, clock.timeContinue_);
        auto show_stop = !isExpired(state.time_, clock.timeStop_);
        auto show_transport = show_start || show_continue || show_stop;
        auto show_spp = !isExpired(state.time_, clock.timeSpp_);
        auto show_clock = show_bpm || show_spp || show_transport;
        if (!show_clock)
        {
            return;
        }
        
        state.offset_ += Y_CLOCK;
        
        int clock_width = state.layout.rowWidthFrom(X_PARAM, X_CLOCK_BPM);
        
        // draw clock header
        g.setColour(theme_.colorData);
        g.setFont(state.labelFont);
        drawRowText(g, String("CLOCK"),
                   state.layout.x(X_CLOCK), state.offset_,
                   state.layout.rowWidthFrom(X_CLOCK), state.labelHeight,
                   Justification::centredLeft);
        
        // draw BPM
        if (show_bpm)
        {
            g.setColour(theme_.colorController);
            g.setFont(state.labelFont);
            drawRowText(g, "BPM",
                       state.layout.x(X_PARAM), state.offset_,
                       clock_width, state.labelHeight,
                       Justification::centredLeft);
            
            g.setColour(theme_.colorData);
            g.setFont(state.dataFont);
            drawRowText(g, outputBpm(clock.bpm_),
                       state.layout.x(X_PARAM), state.offset_,
                       clock_width, state.dataHeight,
                       Justification::centredRight);
            
            state.offset_ += state.labelHeight;
        }
        
        if (show_spp)
        {
            g.setColour(theme_.colorController);
            g.setFont(state.labelFont);
            drawRowText(g, "SPP", state.layout.x(X_PARAM), state.offset_, clock_width,
                        state.labelHeight, Justification::centredLeft);
            g.setColour(theme_.colorData);
            g.setFont(state.dataFont);
            const bool compact = clock_width < state.layout.x(110);
            if (compact) state.offset_ += state.labelHeight;
            drawRowText(g, clock.songPosition(), state.layout.x(compact ? X_CLOCK : X_PARAM), state.offset_,
                        compact ? state.layout.rowWidthFrom(X_CLOCK, X_CLOCK_BPM) : clock_width,
                        state.dataHeight, Justification::centredRight);
            state.offset_ += state.labelHeight;
        }

        // draw transport
        if (show_transport)
        {
            if (show_start)
            {
                g.setColour(theme_.colorPositive);
                g.setFont(state.labelFont);
                drawRowText(g, "START",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, state.labelHeight,
                           Justification::centredLeft);
            }
            
            if (show_continue)
            {
                g.setColour(theme_.colorPositive);
                g.setFont(state.labelFont);
                drawRowText(g, "CONT",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, state.labelHeight,
                           Justification::centred);
            }
            
            if (show_stop)
            {
                g.setColour(theme_.colorNegative);
                g.setFont(state.labelFont);
                drawRowText(g, "STOP",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, state.dataHeight,
                           Justification::centredRight);
            }
            
            state.offset_ += state.labelHeight;
        }
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_CLOCK_PADDING;
    }
    
    /** Paints Sysex section. */
    void paintSysex(Graphics& g, ChannelPaintState& state, const Sysex& sysex)
    {
        state.offset_ += Y_SYSEX;
        
        int sysex_width = state.layout.rowWidthFrom(X_SYSEX, X_SYSEX_LENGTH);
        
        // draw SysEx header and length
        g.setColour(theme_.colorData);
        g.setFont(state.labelFont);
        drawRowText(g, String("SYSEX"),
                   state.layout.x(X_SYSEX), state.offset_,
                   state.layout.rowWidthFrom(X_SYSEX), state.labelHeight,
                   Justification::centredLeft);
        
        g.setColour(theme_.colorLabel);
        g.setFont(state.labelFont);
        drawRowText(g, output14Bit(sysex.length_),
                   state.layout.x(X_SYSEX), state.offset_,
                   sysex_width, state.dataHeight,
                   Justification::centredRight);
        
        state.offset_ += state.labelHeight;
        
        // draw sysex data
        g.setColour(theme_.colorData);
        g.setFont(state.labelFont);
        
        int columns = 1;
        while (columns < config::sysexBytesPerRow &&
               state.layout.x(X_SYSEX_DATA + (columns + 1) * X_SYSEX_DATA_WIDTH) <= state.layout.availablePixels)
            ++columns;
        
        for (int i = 0; i < Sysex::MAX_SYSEX_DATA && i < sysex.length_;) {
            int i_row = std::min(i + columns, int(Sysex::MAX_SYSEX_DATA));
            
            int data_x = X_SYSEX_DATA;
            for (; i < i_row && i < sysex.length_; ++i) {
                drawRowText(g, output7Bit(sysex.data_[i]),
                           state.layout.x(data_x), state.offset_,
                           state.layout.span(data_x, data_x + X_SYSEX_DATA_WIDTH), state.dataHeight,
                           Justification::centredRight);
                data_x += X_SYSEX_DATA_WIDTH;
            }
            
            state.offset_ += state.labelHeight;
        }
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_SYSEX_PADDING;
    }
    
    /** Paints channel header and separator. */
    void paintChannelHeader(Graphics& g, ChannelPaintState& state, const ActiveChannel& channel)
    {
        g.setColour(theme_.colorData);
        g.setFont(state.labelFont);
        state.offset_ += Y_CHANNEL;
        drawRowText(g, String("CH ") + output7Bit(channel.number_ + 1),
                   state.layout.x(X_CHANNEL), state.offset_,
                   state.layout.rowWidthFrom(X_CHANNEL), state.labelHeight,
                   Justification::centredLeft);
        
        if (channel.mpeMember_ != MpeMember::mpeNone)
        {
            g.setColour(theme_.colorLabel);
            drawRowText(g, "MPE",
                       state.layout.x(X_CHANNEL_MPE), state.offset_,
                       state.layout.rowWidthFrom(X_CHANNEL_MPE), state.labelHeight,
                       Justification::centredLeft);
            auto mpe_label = String("");
            
            if (channel.mpeManager_)
            {
                mpe_label = "MGR";
            }
            else if (channel.mpeMember_ == MpeMember::mpeLower)
            {
                mpe_label = "LZ";
            }
            else if (channel.mpeMember_ == MpeMember::mpeUpper)
            {
                mpe_label = "UZ";
            }
            g.setColour(theme_.colorLabel);
            drawRowText(g, mpe_label,
                       state.layout.x(X_CHANNEL_MPE_TYPE), state.offset_,
                       state.layout.rowWidthFrom(X_CHANNEL_MPE_TYPE), state.labelHeight,
                       Justification::centredLeft);
        }
        state.offset_ += state.labelHeight;
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_CHANNEL_PADDING;
    }
    
    /** Paints Program Change row. */
    void paintProgramChange(Graphics& g, ChannelPaintState& state, const ActiveChannel& channel)
    {
        auto& program_change = channel.programChange_;
        if (!isExpired(state.time_, program_change.current_.time_))
        {
            // write the texts
            
            g.setColour(theme_.colorLabel);
            g.setFont(state.labelFont);
            drawRowText(g, String("PRGM ") + output7Bit(program_change.current_.value_),
                       0, state.offset_ - Y_CHANNEL_PADDING - Y_SEPARATOR - HEIGHT_SEPARATOR - state.labelHeight,
                       state.layout.rowWidthFrom(0, X_PRGM), state.labelHeight,
                       Justification::centredRight);
        }
    }
    
    /** Paints Pitch Bend row and visualization. */
    int paintPitchBend(Graphics& g, ChannelPaintState& state, const ActiveChannel& channel)
    {
        int y_offset = state.offset_;
        
        const auto& pitch_bend = channel.pitchBend_;
        if (!isExpired(state.time_, pitch_bend.current_.time_))
        {
            y_offset += Y_PB;
            
            Colour pb_color = theme_.colorLabel;
            if (pitch_bend.current_.value_ > 0x2000)
            {
                pb_color = theme_.colorPositive;
            }
            else if (pitch_bend.current_.value_ < 0x2000)
            {
                pb_color = theme_.colorNegative;
            }
            
            int pb_width = state.layout.rowWidthFrom(X_PB, X_PB_DATA);
            
            // draw the pitch bend text
            g.setColour(pb_color);
            g.setFont(state.labelFont);
            drawRowText(g, "PB",
                       state.layout.x(X_PB), y_offset,
                       pb_width, state.labelHeight,
                       Justification::centredLeft);
            
            g.setColour(theme_.colorData);
            g.setFont(state.dataFont);
            drawRowText(g, output14Bit(pitch_bend.current_.value_),
                       state.layout.x(X_PB), y_offset,
                       pb_width, state.dataHeight,
                       Justification::centredRight);
            
            y_offset += state.labelHeight;
            
            // draw pitchbend indicator
            paintVisualization(g, state, y_offset, pitch_bend, 0x2000, 0x3FFF,
                               true, theme_.colorPositive, theme_.colorNegative,
                               state.layout.x(X_PB), y_offset,
                               pb_width, graphHeightForRow(state, Y_PB, config::graphMedium));
            
        }
        
        return y_offset;
    }
    
    /** Paints RPN, NRPN, or HRCC parameter rows and visualizations. */
    int paintParameters(Graphics& g, ChannelPaintState& state, ParamType type, const Parameters& parameters)
    {
        int y_offset = state.offset_;
        
        for (const auto& [number, param] : parameters.param_)
        {
            if (!isExpired(state.time_, param.current_.time_))
            {
                y_offset += Y_PARAM;

                // Reserve disjoint cells even when a long RPN description is shown.
                const int left = state.layout.stackControllers() ? X_CHANNEL : X_PARAM;
                const int x = state.layout.x(left);
                const int param_width = state.layout.rowWidthFrom(left, X_PARAM_DATA);
                const int labelWidth = param_width * layout::PARAM_LABEL_PERCENT / 100;
                const int valueStart = labelWidth + state.layout.x(layout::PARAM_VALUE_GAP);
                const int valueWidth = param_width - valueStart;

                // draw the parameter text
                g.setColour(theme_.colorController);
                g.setFont(state.labelFont);
                String name;
                switch (type)
                {
                    case PARAM_HRCC: name = "HRCC"; break;
                    case PARAM_RPN: name = "RPN"; break;
                    case PARAM_NRPN: name = "NRPN"; break;
                }
                if (labelWidth > 0)
                    g.drawFittedText(name + String(" ") + output14Bit(number),
                                     x, y_offset, labelWidth, state.labelHeight,
                                     Justification::centredLeft, 1);

                // draw the parameter value
                g.setColour(theme_.colorData);
                g.setFont(state.dataFont);
                auto colourPositive = theme_.colorController;
                auto colourNegative = theme_.colorController;
                auto bidirectional = false;
                auto param_text = output14Bit(param.current_.value_);
                // handle standard RPN numbers and provide meaningful output for them
                if (type == PARAM_RPN)
                {
                    auto msb_only = (param.current_.value_ >> 7) & 0x7F;
                    if (number == 0)
                    {
                        auto param_cents = String();
                        auto cents = param.current_.value_ & 0x7f;
                        if (cents > 0)
                        {
                            param_cents = String(" ") + String(param.current_.value_ & 0x7F);
                        }
                        param_text = String("PB SNS ") + String(msb_only) + param_cents;
                    }
                    else if (number == 1)
                    {
                        param_text = String("FTUN ") + String(((param.current_.value_ - 8192) * 100.0) / 8192.0, config::fineTuneDecimals);
                        bidirectional = true;
                        colourPositive = theme_.colorPositive;
                        colourNegative = theme_.colorNegative;
                    }
                    else if (number == 2)
                    {
                        param_text = String("CTUN ") + String(msb_only - 64);
                        bidirectional = true;
                        colourPositive = theme_.colorPositive;
                        colourNegative = theme_.colorNegative;
                    }
                    else if (number == 3)
                    {
                        param_text = String("TUN PC ") + String(msb_only);
                    }
                    else if (number == 4)
                    {
                        param_text = String("TUN BS ") + String(msb_only);
                    }
                    else if (number == 6 && msb_only <= 0xF)
                    {
                        if (param.current_.value_ == 0)
                        {
                            param_text = String("MPE OFF");
                        }
                        else
                        {
                            param_text = String("MPE RANGE ") + String(msb_only);
                        }
                    }
                }

                if (valueWidth > 0)
                    g.drawFittedText(param_text, x + valueStart, y_offset,
                                     valueWidth, state.dataHeight, Justification::centredRight, 1);

                y_offset += state.labelHeight;

                // draw value indicator
                paintVisualization(g, state, y_offset, param, 0x2000, 0x3FFF,
                                   bidirectional, colourPositive, colourNegative,
                                   x, y_offset,
                                   param_width, graphHeightForRow(state, Y_PARAM, config::graphMedium));
            }
        }
        
        return y_offset;
    }
    
    /** Paints Note On/Off and Poly Pressure rows. */
    int paintNotes(Graphics& g, ChannelPaintState& state, const ActiveChannel& channel)
    {
        int y_offset = -1;
        
        auto& notes = channel.notes_;
        if (!isExpired(state.time_, notes.time_))
        {
            for (int i = 0; i < 128; ++i)
            {
                auto& note_on = notes.noteOn_[i];
                auto& note_off = notes.noteOff_[i];
                
                auto note_on_expired = isExpired(state.time_, note_on.current_.time_);
                const auto& pressure = note_on.polyPressure_;
                auto polypressure_expired = isExpired(state.time_, pressure.current_.time_);
                if (!note_on_expired || !polypressure_expired)
                {
                    if (y_offset == -1)
                    {
                        y_offset = state.offset_;
                    }
                    
                    y_offset += Y_NOTE;
                    
                    // draw note text
                    
                    auto note_color = !isExpired(state.time_, note_off.current_.time_) ? theme_.colorNegative : theme_.colorPositive;
                    g.setColour(note_color);
                    g.setFont(state.labelFont);
                    drawRowText(g, outputNote(i),
                               state.layout.x(X_NOTE), y_offset,
                               state.layout.span(X_NOTE, X_NOTE_DATA), state.labelHeight,
                               Justification::centredLeft);
                    
                    if (!note_on_expired)
                    {
                        int note_width = state.layout.span(X_ON_OFF, X_NOTE_DATA);
                        g.setColour(theme_.colorLabel);
                        g.setFont(state.labelFont);
                        drawRowText(g, "ON",
                                   state.layout.x(X_ON_OFF), y_offset,
                                   note_width, state.labelHeight,
                                   Justification::centredLeft);
                        
                        g.setColour(theme_.colorData);
                        g.setFont(state.dataFont);
                        drawRowText(g, output7Bit(note_on.current_.value_),
                                   state.layout.x(X_ON_OFF), y_offset,
                                   note_width, state.dataHeight,
                                   Justification::centredRight);
                        
                        y_offset += state.labelHeight;
                        
                        // draw velocity indicator
                        g.setColour(theme_.colorTrack);
                        if (note_width > 0)
                            g.fillRect(state.layout.x(X_ON_OFF), y_offset, note_width, HEIGHT_INDICATOR);
                        
                        auto velocity_color = theme_.colorPositive;
                        
                        g.setColour(velocity_color);
                        const int velocityWidth = (note_width * note_on.current_.value_) / 127;
                        if (velocityWidth > 0)
                            g.fillRect(state.layout.x(X_ON_OFF), y_offset, velocityWidth, HEIGHT_INDICATOR);
                        
                        y_offset += HEIGHT_INDICATOR;
                    }
                    
                    if (!polypressure_expired)
                    {
                        // draw polypressure text
                        if (!note_on_expired)
                        {
                            y_offset += Y_PP;
                        }
                        
                        int pp_width = state.layout.span(X_PP, X_PP_DATA);
                        g.setColour(theme_.colorLabel);
                        g.setFont(state.labelFont);
                        drawRowText(g, "PP",
                                   state.layout.x(X_PP), y_offset,
                                   pp_width, state.labelHeight,
                                   Justification::centredLeft);
                        
                        g.setColour(theme_.colorData);
                        g.setFont(state.dataFont);
                        drawRowText(g, output7Bit(pressure.current_.value_),
                                   state.layout.x(X_PP), y_offset,
                                   pp_width, state.dataHeight,
                                   Justification::centredRight);
                        
                        y_offset += state.labelHeight;
                        
                        // draw polypressure indicator
                        paintVisualization(g, state, y_offset, pressure, 0x40, 0x7f,
                                           false, note_color, note_color,
                                           state.layout.x(X_PP), y_offset,
                                           pp_width, graphHeightForRow(state, Y_PP));
                        
                    }
                }
                
                if (!isExpired(state.time_, note_off.current_.time_))
                {
                    if (y_offset == -1)
                    {
                        y_offset = state.offset_;
                    }
                    
                    y_offset += Y_NOTE;
                    
                    // draw note text
                    auto note_color = theme_.colorNegative;
                    
                    if (isExpired(state.time_, note_on.current_.time_))
                    {
                        g.setColour(note_color);
                        g.setFont(state.labelFont);
                        drawRowText(g, outputNote(i),
                                   state.layout.x(X_NOTE), y_offset,
                                   state.layout.span(X_NOTE, X_NOTE_DATA), state.labelHeight,
                                   Justification::centredLeft);
                    }
                    
                    int note_width = state.layout.span(X_ON_OFF, X_NOTE_DATA);
                    g.setColour(theme_.colorLabel);
                    g.setFont(state.labelFont);
                    drawRowText(g, "OFF",
                               state.layout.x(X_ON_OFF), y_offset,
                               note_width, state.labelHeight,
                               Justification::centredLeft);
                    
                    g.setColour(theme_.colorData);
                    g.setFont(state.dataFont);
                    drawRowText(g, output7Bit(note_off.current_.value_),
                               state.layout.x(X_ON_OFF), y_offset,
                               note_width, state.dataHeight,
                               Justification::centredRight);
                    
                    y_offset += state.labelHeight;
                    
                    // draw velocity indicator
                    
                    g.setColour(theme_.colorTrack);
                    if (note_width > 0)
                        g.fillRect(state.layout.x(X_ON_OFF), y_offset, note_width, HEIGHT_INDICATOR);
                    
                    auto velocity_color = theme_.colorNegative;
                    
                    g.setColour(velocity_color);
                    const int velocityWidth = (note_width * note_off.current_.value_) / 127;
                    if (velocityWidth > 0)
                        g.fillRect(state.layout.x(X_ON_OFF), y_offset, velocityWidth, HEIGHT_INDICATOR);
                    
                    y_offset += HEIGHT_INDICATOR;
                }
            }
        }
        
        return y_offset;
    }
    
    /** Paints CC (control change) rows and visualizations. */
    int paintControlChanges(Graphics& g, ChannelPaintState& state, const ActiveChannel& channel)
    {
        int y_offset = -1;
        
        const auto& pressure = channel.channelPressure_;
        if (!isExpired(state.time_, pressure.current_.time_))
        {
            paintControlChangeEntry(g, state, y_offset, String("CP"), pressure);
        }
        
        auto& control_changes = channel.controlChanges_;
        if (!isExpired(state.time_, control_changes.time_))
        {
            for (int i = 0; i < 128; ++i)
            {
                const auto& cc = control_changes.controlChange_[i];
                if (!isExpired(state.time_, cc.current_.time_))
                {
                    paintControlChangeEntry(g, state, y_offset, String("CC ") + output7Bit(i), cc);
                }
            }
        }
        
        return y_offset;
    }
    
    /** Paints a single CC or Pressure row. */
    void paintControlChangeEntry(Graphics& g, ChannelPaintState& state, int& yOffset, const String& label, const ChannelMessage& message)
    {
        if (yOffset == -1)
        {
            yOffset = state.offset_;
        }
        
        yOffset += Y_CC;
        
        // write label text
        const int left = state.layout.controllerLeft();
        int cc_width = state.layout.rowWidthFrom(left, X_CC_DATA);
        g.setColour(theme_.colorController);
        g.setFont(state.labelFont);
        drawRowText(g, label,
                   state.layout.x(left), yOffset,
                   cc_width, state.labelHeight,
                   Justification::centredLeft);
        
        g.setColour(theme_.colorData);
        g.setFont(state.dataFont);
        drawRowText(g, output7Bit(message.current_.value_),
                   state.layout.x(left), yOffset,
                   cc_width, state.dataHeight,
                   Justification::centredRight);
        
        yOffset += state.labelHeight;
        
        // draw value indicator
        paintVisualization(g, state, yOffset, message, 0x40, 0x7f,
                           false, theme_.colorController, theme_.colorController,
                           state.layout.x(left), yOffset,
                           cc_width, graphHeightForRow(state, Y_CC));
    }
    
    int graphHeightForRow(const ChannelPaintState& state, int spacing, int minimum = config::graphCompact) const
    {
        // A restored settings file can contain values outside the three UI choices.
        const auto rows = std::clamp(settingsManager_->getSettings().getControlGraphHeight(), minimum, config::graphLarge);
        return HEIGHT_INDICATOR + (spacing + state.labelHeight + HEIGHT_INDICATOR) * rows;
    }

    /** Paints mini-graph/bar for current value/history. */
    void paintVisualization(Graphics& g, ChannelPaintState& state, int& yOffset, const ChannelMessage& message, int centerValue, int maxValue,
                            bool bidirectional, Colour colourPositive, Colour colourNegative, int graphLeft, int graphTop, int graphWidth, int graphHeight)
    {
        // Message is a row snapshot. Clip in the renderer, without mutating live history.
        const int64 graph_t = ((state.time_.toMilliseconds() + RENDER_TIME_UNIT_MS) / RENDER_TIME_UNIT_MS) * RENDER_TIME_UNIT_MS;
        if (graphWidth <= 0 || maxValue <= 0 || (bidirectional && (centerValue <= 0 || maxValue <= 1)))
        {
            yOffset += settingsManager_->getSettings().getVisualization() == Visualization::visualizationBar
                         ? HEIGHT_INDICATOR : std::max(0, graphHeight);
            return;
        }

        // draw bar
        if (settingsManager_->getSettings().getVisualization() == Visualization::visualizationBar)
        {
            g.setColour(theme_.colorTrack);
            g.fillRect(graphLeft, yOffset,
                       graphWidth, HEIGHT_INDICATOR);
            
            int indicator_x = graphLeft;
            int indicator_width = (graphWidth * message.current_.value_) / maxValue;
            int indicator_range = graphWidth / 2;
            if (bidirectional)
            {
                indicator_x = graphLeft + indicator_range + 1;
                indicator_width = (indicator_range * (message.current_.value_ - centerValue)) / centerValue;
            }
            
            if (message.current_.value_ >= centerValue)
            {
                g.setColour(colourPositive);
            }
            else
            {
                g.setColour(colourNegative);
                if (bidirectional)
                {
                    indicator_x = graphLeft + indicator_range + indicator_width;
                    indicator_width = abs(indicator_width);
                }
            }
            
            indicator_width = std::min(indicator_width, graphLeft + graphWidth - indicator_x);
            if (indicator_width > 0)
                g.fillRect(indicator_x, yOffset, indicator_width, HEIGHT_INDICATOR);
            
            yOffset += HEIGHT_INDICATOR;
        }
        // draw graph
        else
        {
            g.setColour(theme_.colorTrack);
            if (graphHeight <= 0)
                return;
            if (!g.clipRegionIntersects({graphLeft, graphTop, graphWidth, graphHeight}))
            {
                yOffset += graphHeight;
                return;
            }
            g.fillRect(graphLeft, graphTop,
                       graphWidth, graphHeight);
            
            if (bidirectional)
            {
                g.setColour(theme_.colorSeparator);
                g.fillRect(graphLeft, graphTop + graphHeight / 2, graphWidth, HEIGHT_INDICATOR);
            }

            auto graph_total_width = 0;
            
            paintGraphEntry(g, message.current_, graph_t, graph_total_width, centerValue, maxValue,
                            bidirectional, colourPositive, colourNegative, graphLeft, graphTop, graphWidth, graphHeight);
            for (auto it = message.history_.rbegin(); it != message.history_.rend() && graph_total_width < graphWidth; ++it)
            {
                paintGraphEntry(g, *it, graph_t, graph_total_width, centerValue, maxValue,
                                bidirectional, colourPositive, colourNegative, graphLeft, graphTop, graphWidth, graphHeight);
            }
            
            yOffset += graphHeight;
        }
    }
    
    void paintGraphEntry(Graphics& g, const TimedValue& tv, int64 graph_t, int& graphTotalWidth, int centerValue, int maxValue,
                         bool bidirectional, Colour colourPositive, Colour colourNegative, int graphLeft, int graphTop, int graphWidth, int graphHeight)
    {
        auto graph_right = graphLeft + graphWidth;
        auto graph_entry_width = std::min(graphWidth - graphTotalWidth, int(std::min<int64>(graphWidth, std::max<int64>(0, (graph_t - tv.time_.toMilliseconds()) / RENDER_TIME_UNIT_MS))) - graphTotalWidth);
        if (graph_entry_width > 0)
        {
            auto graph_entry_left = graph_right - graph_entry_width - graphTotalWidth;
            auto graph_entry_height = (graphHeight * tv.value_) / maxValue;
            auto graph_entry_top = graphTop + graphHeight - graph_entry_height;
            int graph_entry_range = graphHeight / 2;
            if (bidirectional)
            {
                graph_entry_height = abs(graphHeight * (tv.value_ - centerValue)) / (maxValue - 1);
            }
            
            if (tv.value_ >= centerValue)
            {
                g.setColour(colourPositive);
                if (bidirectional)
                {
                    graph_entry_top = graphTop + graph_entry_range - graph_entry_height;
                }
            }
            else
            {
                g.setColour(colourNegative);
                if (bidirectional)
                {
                    graph_entry_top = graphTop + graph_entry_range + 1;
                }
            }
            
            graph_entry_height = std::min(graph_entry_height, graphTop + graphHeight - graph_entry_top);
            if (graph_entry_height > 0)
                g.fillRect(graph_entry_left, graph_entry_top, graph_entry_width, graph_entry_height);
            graphTotalWidth += graph_entry_width;
        }
    }
    
    bool isExpired(const Time& currentTime, const Time& messageTime)
    {
        if (messageTime.toMilliseconds() == 0)
        {
            return true;
        }
        auto delay = settingsManager_->getSettings().getTimeoutDelay();
        if (delay == config::timeoutNever)
        {
            return false;
        }
        return (currentTime - messageTime).inSeconds() > delay;
    }
    
    String output7BitAsHex(int v)
    {
        return String::toHexString(v).paddedLeft('0', 2).toUpperCase() + "H";
    }
    
    String output7Bit(int v)
    {
        if (settingsManager_->getSettings().getNumberFormat() == NumberFormat::formatHexadecimal)
        {
            return output7BitAsHex(v);
        }
        else
        {
            return String(v);
        }
    }
    
    String output14BitAsHex(int v)
    {
        return String::toHexString(v).paddedLeft('0', 4).toUpperCase() + "H";
    }
    
    String output14Bit(int v)
    {
        if (settingsManager_->getSettings().getNumberFormat() == NumberFormat::formatHexadecimal)
        {
            return output14BitAsHex(v);
        }
        else
        {
            return String(v);
        }
    }
    
    String outputNote(int noteNumber)
    {
        if (settingsManager_->getSettings().getNoteFormat() == NoteFormat::formatNumber)
        {
            return output7Bit(noteNumber);
        }
        else
        {
            auto octave = settingsManager_->getSettings().getOctaveMiddleC();
            return MidiMessage::getMidiNoteName(noteNumber, config::useSharps, config::showOctave, octave);
        }
    }
    
    String outputBpm(double bpm)
    {
        return String(roundToInt(bpm));
    }
    
};

// This listener outlives the input and has no reference to its component.
struct DeviceInput final : MidiInputCallback
{
    MidiDisplayQueue queue;
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& msg) override
    {
        const auto token = queue.session();
        queue.push(token, msg.getRawData(), msg.getRawDataSize(),
                   msg.getTimeStamp(), Time::currentTimeMillis());
    }
};

struct MidiDeviceComponent::Pimpl
{
    MidiDeviceComponent* const owner_;
    SettingsManager* const settingsManager_;
    Theme& theme_;
    MidiDeviceInfo deviceInfo_;
    DeviceState model;
    DevicePainter painter { model, owner_, settingsManager_, theme_, {}, 0 };
    Time lastRender_;
    std::unique_ptr<DeviceInput> input_;
    MidiDisplayQueue* queue_ = nullptr;
    MidiDisplayQueue::Token session_ = 0;
    std::unique_ptr<StandaloneMidiInput> midiIn_;

    Pimpl(MidiDeviceComponent* owner, SettingsManager* manager, const String& name, MidiDisplayQueue* queue) :
    owner_(owner),
    settingsManager_(manager),
    theme_(manager->getSettings().getTheme()),
    deviceInfo_({ name, ""}),
    queue_(queue),
    session_(queue ? queue->attach() : 0)
    {
    }
    
    Pimpl(MidiDeviceComponent* owner, SettingsManager* manager, const MidiDeviceInfo info) :
    owner_(owner),
    settingsManager_(manager),
    theme_(manager->getSettings().getTheme()),
    deviceInfo_(info),
    input_(std::make_unique<DeviceInput>()),
    queue_(&input_->queue),
    session_(queue_->attach())
    {
        midiIn_ = StandaloneMidiInput::open(info.identifier, *input_);
#if SHOW_TEST_DATA
        model.showTestData(deviceInfo_);
#endif
    }

    ~Pimpl()
    {
        if (queue_) queue_->detach(session_);
        midiIn_.reset();
    }

    void drain()
    {
        if (midiIn_ && midiIn_->consumeInputLoss() && queue_)
        {
            session_ = queue_->attach();
            model.resetChannelData();
        }
        if (queue_ && !queue_->drain(session_, [this](const DisplayEvent& e) { model.apply(e); }))
            model.resetChannelData();
    }

    int getStandardWidth() const { return sm::getStandardWidth(); }
    int getVisibleHeight() const { return painter.getVisibleHeight(); }
    void resized() { model.dirty_ = true; }
    void setPaused(bool paused) { drain(); model.setPaused(paused); }
    void resetChannelData()
    {
        if (queue_ && queue_->session() == session_) session_ = queue_->attach();
        model.resetChannelData();
        painter.channelOrder_.clear();
    }
    void paint(Graphics& g)
    {
        model.prepareFrame(Time::getCurrentTime(), settingsManager_->getSettings().getTimeoutDelay());
        painter.paint(g, deviceInfo_, midiIn_ != nullptr);
    }

    void render()
    {
        const auto t = Time::getCurrentTime();

        drain();
        if (model.dirty_ || (t - lastRender_).inMilliseconds() >= graphUnitMs)
        {
            model.dirty_ = false;
            lastRender_ = t;
            owner_->repaint();
        }
    }
    
    bool isInterestedInFileDrag(const StringArray& files)
    {
        for (auto file : files)
        {
            if (file.endsWithIgnoreCase(config::themeExtension))
            {
                return true;
            }
        }
        
        return false;
    }
    
    void filesDropped(const StringArray& files, int, int)
    {
        settingsManager_->importThemeFiles(files);
    }
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
};

/**
 * @class MidiDeviceComponent
 * @brief UI component for a single MIDI device.
 */

/** Constructor for a virtual or named MIDI device. */
MidiDeviceComponent::MidiDeviceComponent(SettingsManager* manager, const String& name) : MidiDeviceComponent(manager, name, nullptr) {}
MidiDeviceComponent::MidiDeviceComponent(SettingsManager* manager, const String& name, MidiDisplayQueue* queue)
    : pimpl_(new Pimpl(this, manager, name, queue)) {}
/** Constructor for a MIDI device with detailed info. */
MidiDeviceComponent::MidiDeviceComponent(SettingsManager* manager, const MidiDeviceInfo& info) : pimpl_(new Pimpl(this, manager, info)) {}
/** Destructor. */
MidiDeviceComponent::~MidiDeviceComponent() = default;

/** Returns standard device width, DPI-aware. */
int MidiDeviceComponent::getStandardWidth() const   { return pimpl_->getStandardWidth(); }
/** Returns visible height of this device's UI. */
int MidiDeviceComponent::getVisibleHeight() const   { return pimpl_->getVisibleHeight(); }

Time MidiDeviceComponent::getLastActivityTime() const { return pimpl_->model.lastActivity_; }
void MidiDeviceComponent::retryInput()
{
    if (pimpl_->input_ && !pimpl_->midiIn_)
        pimpl_->midiIn_ = StandaloneMidiInput::open(pimpl_->deviceInfo_.identifier, *pimpl_->input_);
}
void MidiDeviceComponent::render()            { pimpl_->render(); }
/** Paints the UI for this device. */
void MidiDeviceComponent::paint(Graphics& g)  { pimpl_->paint(g); }
/** Handles component resize. */
void MidiDeviceComponent::resized()           { pimpl_->resized(); }
/** Pause/resume display updates. */
void MidiDeviceComponent::setPaused(bool p)   { pimpl_->setPaused(p); }
/** Clears all channel/controller data. */
void MidiDeviceComponent::resetChannelData()  { pimpl_->resetChannelData(); }

/** Handles incoming MIDI message. */
void MidiDeviceComponent::handleIncomingMidiMessage(const MidiMessage& m)
{
    if (MessageManager::getInstance()->isThisTheMessageThread())
        pimpl_->model.apply(m, Time::getCurrentTime());
}
/** Accepts drag-and-drop for SVG themes. */
bool MidiDeviceComponent::isInterestedInFileDrag(const StringArray& f)      { return pimpl_->isInterestedInFileDrag(f); }
/** Handles dropped files (e.g. SVG theme import). */
void MidiDeviceComponent::filesDropped(const StringArray& f, int x, int y)  { pimpl_->filesDropped(f, x, y); }
}
