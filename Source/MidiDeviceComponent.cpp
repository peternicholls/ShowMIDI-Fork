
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

#include "MidiDeviceComponent.h"
#include "ChannelState.h"
#include "GraphHistory.h"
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

// MIDI ingestion and history ownership are independent of Graphics.
struct DeviceState
{
    std::atomic_bool dirty_ { true };
    bool paused_ { false };
    ActiveChannels channels_;
    std::deque<double> midiTimeStamps_;
    std::mutex paramsLock_;
    std::mutex historyLock_;
    Time pausedTime_;
    ActiveChannels pausedChannels_;

    static constexpr int TIMESTAMP_QUEUE_SIZE = 48;
    static constexpr double BPM_MIN = 20.0;
    static constexpr double BPM_MAX = 360.0;
    
    void showTestData(MidiDeviceInfo& deviceInfo_)
    {
        const auto t = Time::getCurrentTime();
        
        deviceInfo_ = {"MIDI Instrument Name", deviceInfo_.identifier};
        
        auto& sysex = channels_.sysex_;
        sysex.time_ = t;
        sysex.length_ = 0xC;
        uint8_t data[Sysex::MAX_SYSEX_DATA] = {
            0x1, 0x2, 0xA, 0x7F, 0x0, 0xFE, 0x0, 0xAA, 0x1, 0x7E,
            0x1, 0x2, 0xA, 0x7F, 0x0, 0xFE, 0x0, 0xAA, 0x1, 0x7E};
        memcpy(sysex.data_, data, Sysex::MAX_SYSEX_DATA);
        
        auto& clock = channels_.clock_;
        clock.bpm_ = 111.1;
        clock.timeBpm_ = t;
        clock.timeStart_ = t;
        clock.timeContinue_ = t;
        clock.timeStop_ = t;
        
        auto& channel1 = channels_.channel_[0];
        channel1.mpeManager_ = true;
        channel1.mpeMember_ = MpeMember::mpeLower;
        channel1.time_ = t;
        channel1.programChange_.current_.value_ = 0;
        channel1.programChange_.current_.time_ = t;
        channel1.pitchBend_.current_.value_ = 9256;
        channel1.pitchBend_.current_.time_ = t;
        channel1.notes_.time_ = t;
        channel1.notes_.noteOn_[61].current_.value_ = 127;
        channel1.notes_.noteOn_[61].current_.time_ = t;
        channel1.notes_.noteOn_[61].polyPressure_.current_.value_ = 0;
        channel1.notes_.noteOn_[79].current_.value_ = 38;
        channel1.notes_.noteOn_[79].current_.time_ = t;
        channel1.notes_.noteOn_[79].polyPressure_.current_.value_ = 120;
        channel1.notes_.noteOn_[79].polyPressure_.current_.time_ = t;
        channel1.channelPressure_.current_.value_ = 76;
        channel1.channelPressure_.current_.time_ = t;
        channel1.controlChanges_.time_ = t;
        channel1.controlChanges_.controlChange_[74].current_.value_ = 127;
        channel1.controlChanges_.controlChange_[74].current_.time_ = t;
        auto& cc74_history = channel1.controlChanges_.controlChange_[74].history_;
        auto cc74_t = t.toMilliseconds();
        cc74_history.push_back({Time(cc74_t -= 100), 100});
        cc74_history.push_back({Time(cc74_t -= 100), 99});
        cc74_history.push_back({Time(cc74_t -= 100), 95});
        cc74_history.push_back({Time(cc74_t -= 700), 90});
        cc74_history.push_back({Time(cc74_t -= 1000), 80});
        cc74_history.push_back({Time(cc74_t -= 3000), 30});
        std::reverse(cc74_history.begin(), cc74_history.end());
        channel1.controlChanges_.controlChange_[7].current_.value_ = 64;
        channel1.controlChanges_.controlChange_[7].current_.time_ = Time(t.toMilliseconds() - 500);
        channel1.controlChanges_.controlChange_[39].current_.value_ = 32;
        channel1.controlChanges_.controlChange_[39].current_.time_ = t;
        channel1.rpns_.time_ = t;
        channel1.rpns_.param_[0].current_.time_ = t;
        channel1.rpns_.param_[0].current_.value_ = (96 << 7) + 50;
        channel1.rpns_.param_[1].current_.time_ = t;
        channel1.rpns_.param_[1].current_.value_ = (127 << 7) + 127;
        channel1.rpns_.param_[2].current_.time_ = t;
        channel1.rpns_.param_[2].current_.value_ = (127 << 7) + 127;
        channel1.rpns_.param_[6].current_.time_ = t;
        channel1.rpns_.param_[6].current_.value_ = 10;
        channel1.hrccs_.time_ = t;
        channel1.hrccs_.param_[7].current_.time_ = t;
        channel1.hrccs_.param_[7].current_.value_ = 64 << 7 | 32 ;
        
        auto& channel16 = channels_.channel_[15];
        channel16.time_ = t;
        channel16.programChange_.current_.value_ = 127;
        channel16.programChange_.current_.time_ = t;
        channel16.pitchBend_.current_.value_ = 0;
        channel16.pitchBend_.current_.time_ = t;
        channel16.notes_.time_ = t;
        channel16.notes_.noteOn_[61].current_.value_ = 127;
        channel16.notes_.noteOn_[61].current_.time_ = t;
        channel16.notes_.noteOn_[61].polyPressure_.current_.value_ = 73;
        channel16.notes_.noteOn_[61].polyPressure_.current_.time_ = t;
        channel16.notes_.noteOn_[79].current_.value_ = 127;
        channel16.notes_.noteOn_[79].current_.time_ = t;
        channel16.notes_.noteOn_[79].polyPressure_.current_.value_ = 0;
        channel16.notes_.noteOff_[79].current_.value_ = 127;
        channel16.notes_.noteOff_[79].current_.time_ = t;
        channel16.channelPressure_.current_.value_ = 76;
        channel16.channelPressure_.current_.time_ = t;
        channel16.controlChanges_.time_ = t;
        channel16.controlChanges_.controlChange_[1].current_.value_ = 124;
        channel16.controlChanges_.controlChange_[1].current_.time_ = t;
        channel16.controlChanges_.controlChange_[45].current_.value_ = 89;
        channel16.controlChanges_.controlChange_[45].current_.time_ = t;
        channel16.controlChanges_.controlChange_[127].current_.value_ = 100;
        channel16.controlChanges_.controlChange_[127].current_.time_ = t;
    }
    
    /** Handles incoming MIDI messages and updates state. */
    void handleIncomingMidiMessage(MidiInput*, const MidiMessage& msg)
    {
        const auto t = Time::getCurrentTime();
        
        if (msg.isSysEx())
        {
            auto& sysex = channels_.sysex_;
            sysex.time_ = t;
            sysex.length_ = msg.getSysExDataSize();
            memset(sysex.data_, 0, Sysex::MAX_SYSEX_DATA);
            memcpy(sysex.data_, msg.getSysExData(), std::min(msg.getSysExDataSize(), Sysex::MAX_SYSEX_DATA));
            dirty_ = true;
            return;
        }
        
        if (msg.isMidiClock())
        {
            auto ts_secs = msg.getTimeStamp();
            
            // keep a queue of MIDI clock timestamps, never exceeding TIMESTAMP_QUEUE_SIZE
            midiTimeStamps_.push_front(ts_secs);
            while (midiTimeStamps_.size() > TIMESTAMP_QUEUE_SIZE)
            {
                midiTimeStamps_.pop_back();
            }
            
            // calculate the average across all the queued timestamps
            // this will be used to filter out outliers
            auto avg_ts = 0.0;
            for (size_t i = 0; i < midiTimeStamps_.size(); i++)
            {
                avg_ts += midiTimeStamps_[i];
            }
            avg_ts /= midiTimeStamps_.size();
            
            // only keep timestamps that are within 1% deviation of the average
            std::vector<double> keep;
            for (size_t i = 0; i < midiTimeStamps_.size(); i++)
            {
                if (fabs(avg_ts - midiTimeStamps_[i]) < avg_ts * 0.01)
                {
                    keep.push_back(midiTimeStamps_[i]);
                }
            }
            
            // if we have at least four valid timestamps, calculate the bpm
            if (keep.size() > 4)
            {
                auto sum = 0.0;
                auto size = (int) keep.size() - 1;
                for (auto i = 0; i < size; i++)
                {
                    sum += fabs(keep[i] - keep[i + 1]);
                }
                sum /= size;
                
                auto bpm = int((600.0 / sum / 24.0) + 0.5) / 10.0;
                bpm = std::min(std::max(bpm, BPM_MIN), BPM_MAX);
                
                if (keep.size() > TIMESTAMP_QUEUE_SIZE / 2)
                {
                    auto& clock = channels_.clock_;
                    if ((t - clock.timeBpm_).inSeconds() > 0.5)
                    {
                        clock.timeBpm_ = t;
                        if (fabs(clock.bpm_ - bpm) >= 0.1)
                        {
                            clock.bpm_ = bpm;
                            dirty_ = true;
                        }
                    }
                }
            }
            return;
        }
        else if (msg.isMidiStart())
        {
            channels_.clock_.timeStart_ = t;
            midiTimeStamps_.clear();
            return;
        }
        else if (msg.isMidiContinue())
        {
            channels_.clock_.timeContinue_ = t;
            midiTimeStamps_.clear();
            return;
        }
        else if (msg.isMidiStop())
        {
            channels_.clock_.timeStop_ = t;
            midiTimeStamps_.clear();
            return;
        }
        
        if (msg.getChannel() <= 0)
        {
            return;
        }
        
        ChannelMessage* channel_message = nullptr;
        std::unique_lock<std::mutex> graphUpdate(historyLock_, std::defer_lock);
        
        auto& channel = channels_.channel_[msg.getChannel() - 1];
        if (msg.isNoteOn())
        {
            auto& notes = channel.notes_;
            notes.time_ = t;
            
            auto& note_off = notes.noteOff_[msg.getNoteNumber()];
            note_off.current_.time_ = Time();
            
            auto& note_on = notes.noteOn_[msg.getNoteNumber()];
            note_on.current_.value_ = msg.getVelocity();
            channel_message = &note_on;
        }
        else if (msg.isNoteOff())
        {
            auto& notes = channel.notes_;
            notes.time_ = t;
            
            auto& note_off = notes.noteOff_[msg.getNoteNumber()];
            note_off.current_.value_ = msg.getVelocity();
            channel_message = &note_off;
        }
        else if (msg.isAftertouch())
        {
            auto& notes = channel.notes_;
            notes.time_ = t;
            
            auto& note_on = notes.noteOn_[msg.getNoteNumber()];
            channel_message = &note_on.polyPressure_;
            graphUpdate.lock();
            collectHistory(channel_message);
            channel_message->current_.value_ = msg.getAfterTouchValue();
        }
        else if (msg.isController())
        {
            auto& control_changes = channel.controlChanges_;
            control_changes.time_ = t;
            
            auto number = msg.getControllerNumber();
            auto value = msg.getControllerValue();
            
            switch (number)
            {
                case 98:
                    channel.lastNrpnLsb_ = value;
                    break;
                case 99:
                    channel.lastNrpnMsb_ = value;
                    break;
                case 100:
                    channel.lastRpnLsb_ = value;
                    // resetting RPN numbers also resets NRPN numbers
                    if (channel.lastRpnLsb_ == 127 && channel.lastRpnMsb_ == 127)
                    {
                        channel.lastNrpnLsb_ = 127;
                        channel.lastNrpnMsb_ = 127;
                    }
                    break;
                case 101:
                    channel.lastRpnMsb_ = value;
                    break;
                default:
                    // Support for 14-bit high resolution control changes as per MIDI 1.0 Detailed Specification v4.2.1:
                    // 1. both MSB and LSB need to be transmitted initially
                    // 2. subsequent fine adjustment can use only the LSB value and reuse the previous MSB value
                    // 3. subsequent major adjustment must retransmit MSB, upon MSB reception the concept of LSB should be set to 0
                    // Additional personal interpretations:
                    // 4. for bullet 3: LSB is only set to 0 when MSB value is different
                    // 5. for bullet 3: if previous MSB value was lower, then LSB is 0, otherwise LSB is 127
                    if (number >= 0 && number < 32)
                    {
                        auto msb_number = number;
                        auto lsb_number = msb_number + 32;
                        auto& msb_tv = control_changes.controlChange_[msb_number].current_;
                        auto& lsb_tv = control_changes.controlChange_[lsb_number].current_;
                        // see bullet 1 above
                        if (msb_tv.time_.toMilliseconds() > 0 &&
                            lsb_tv.time_.toMilliseconds() > 0)
                        {
                            // see bullet 4 above
                            if (msb_tv.value_ != value)
                            {
                                auto msb_value = value;
                                // see bullet 5 above
                                auto lsb_value = 0;
                                if (msb_tv.value_ > msb_value)
                                {
                                    lsb_value = 127;
                                }
                                
                                // see bullets 3, 4, 5 above
                                handle14BitControlChangeValue(t, channel, msb_number, msb_value, lsb_value);
                            }
                        }
                        // we also handle the data entry control change for NRPN and RPN here
                        // since it can potentially be used only as MSB data entry only
                        else if (number == 6)
                        {
                            handleDataEntryControlChange(t, channel, value, 0);
                        }
                    }
                    else if (number >= 32 && number < 64)
                    {
                        auto msb_number = number - 32;
                        auto& msb_tv = control_changes.controlChange_[msb_number].current_;
                        // see bullet 1 above
                        if (msb_tv.time_.toMilliseconds() > 0)
                        {
                            // see bullet 2 above
                            auto msb_value = msb_tv.value_;
                            auto lsb_value = value;
                            handle14BitControlChangeValue(t, channel, msb_number, msb_value, lsb_value);
                        }
                    }
                    break;
            }
            
            channel_message = &control_changes.controlChange_[number];
            graphUpdate.lock();
            collectHistory(channel_message);
            channel_message->current_.value_ = value;
        }
        else if (msg.isProgramChange())
        {
            channel_message = &channel.programChange_;
            channel_message->current_.value_ = msg.getProgramChangeNumber();
        }
        else if (msg.isChannelPressure())
        {
            channel_message = &channel.channelPressure_;
            graphUpdate.lock();
            collectHistory(channel_message);
            channel_message->current_.value_ = msg.getChannelPressureValue();
        }
        else if (msg.isPitchWheel())
        {
            channel_message = &channel.pitchBend_;
            graphUpdate.lock();
            collectHistory(channel_message);
            channel_message->current_.value_ = msg.getPitchWheelValue();
        }
        
        if (channel_message != nullptr)
        {
            channel_message->current_.time_ = t;
            channel.time_ = t;
            dirty_ = true;
        }
    }
    
    void handle14BitControlChangeValue(const Time& t, ActiveChannel& channel, int number, int msbValue, int lsbValue)
    {
        auto was_rpn_or_nrpn = false;
        // handle RPN or NRPN
        if (number == 6)
        {
            was_rpn_or_nrpn = handleDataEntryControlChange(t, channel, msbValue, lsbValue);
        }
        
        // handle Hi-Res Control Change
        if (!was_rpn_or_nrpn)
        {
            const std::lock_guard<std::mutex> lock(paramsLock_);
            
            auto& hrcc = channel.hrccs_;
            collectHistory(&hrcc.param_[number]);
            
            hrcc.time_ = t;
            hrcc.param_[number].current_.time_ = t;
            // see bullet 2 above
            hrcc.param_[number].current_.value_ = (msbValue << 7) + lsbValue;
        }
    }
    
    bool handleDataEntryControlChange(const Time& t, ActiveChannel& channel, int msbValue, int lsbValue)
    {
        const std::lock_guard<std::mutex> lock(paramsLock_);
        
        if (channel.lastRpnMsb_ != 127 || channel.lastRpnLsb_ != 127)
        {
            auto rpn_number = (channel.lastRpnMsb_ << 7) + channel.lastRpnLsb_;
            auto rpn_value = (msbValue << 7) + lsbValue;
            auto& rpns = channel.rpns_;
            collectHistory(&rpns.param_[rpn_number]);
            
            rpns.time_ = t;
            rpns.param_[rpn_number].current_.time_ = t;
            rpns.param_[rpn_number].current_.value_ = rpn_value;
            
            // handle MPE activation message
            if (rpn_number == 6 && msbValue <= 0xf)
            {
                channels_.handleMpeActivation(t, channel, msbValue);
            }
            
            return true;
        }
        // handle NRPN
        else if (channel.lastNrpnMsb_ != 127 || channel.lastNrpnLsb_ != 127)
        {
            auto nrpn_number = (channel.lastNrpnMsb_ << 7) + channel.lastNrpnLsb_;
            auto nrpn_value = (msbValue << 7) + lsbValue;
            auto& nrpns = channel.nrpns_;
            collectHistory(&nrpns.param_[nrpn_number]);
            
            nrpns.time_ = t;
            nrpns.param_[nrpn_number].current_.time_ = t;
            nrpns.param_[nrpn_number].current_.value_ = nrpn_value;
            
            return true;
        }
        
        return false;
    }
    
    /** Caller owns historyLock_ for fixed rows or paramsLock_ for parameter rows. */
    void collectHistory(ChannelMessage* message)
    {
        if (message->current_.time_.toMilliseconds() > 0)
        {
            recordGraphSample(message->history_, message->current_,
                              [](const TimedValue& value) { return value.time_.toMilliseconds(); });
        }
    }
    
    ChannelMessage graphSnapshot(const ChannelMessage& row)
    {
        const std::lock_guard<std::mutex> lock(historyLock_);
        return row;
    }

    void setPaused(bool paused)
    {
        if (paused)
        {
            const std::lock_guard<std::mutex> lock1(paramsLock_);
            const std::lock_guard<std::mutex> lock2(historyLock_);
            pausedTime_ = Time::getCurrentTime();
            pausedChannels_ = channels_;
        }
        
        dirty_ = true;
        paused_ = paused;
    }
    
    void resetChannelData()
    {
        const std::lock_guard<std::mutex> lock1(paramsLock_);
        const std::lock_guard<std::mutex> lock2(historyLock_);
        channels_.reset();
        pausedChannels_.reset();
    }
    

    bool nextParameter(const Parameters& parameters, int& number, Parameter& param)
    {
        const std::lock_guard<std::mutex> lock(paramsLock_);
        const auto next = parameters.param_.upper_bound(number);
        if (next == parameters.param_.end()) return false;
        number = next->first;
        param = next->second;
        return true;
    }

    template<class Expired>
    void pruneParameters(Time t, Parameters& params, Expired isExpired)
    {
        const std::lock_guard<std::mutex> lock(paramsLock_);
        
        auto it_param = params.param_.begin();
        while (it_param != params.param_.end())
        {
            if (isExpired(t, it_param->second.current_.time_))
            {
                it_param = params.param_.erase(it_param);
            }
            else
            {
                ++it_param;
            }
        }
    }
    
};

struct DevicePainter
{
    DeviceState& model;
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
    
    static constexpr int SYSEX_DATA_PER_ROW = 5;
    
    struct ChannelPaintState
    {
        Time time_;
        int offset_ { 0 };
        DeviceLayout layout;
    };
    
    static void drawRowText(Graphics& g, const String& text, int x, int y, int width, int height, Justification alignment)
    {
        if (width > 0 && height > 0)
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
        ChannelPaintState state = { t, 0, { sm::dpiScale(), owner_->getWidth() } };
        
        // draw MIDI port name
        auto port_name = deviceInfo_.name;
        if (!hasInput)
        {
            port_name = port_name + String(model.paused_ ? " (paused)": "");
        }
        g.setFont(theme_.fontLabel());
        g.setColour(theme_.colorData);
        drawRowText(g, port_name,
                   state.layout.x(X_PORT), Y_PORT,
                   state.layout.rowWidthFrom(X_PORT), theme_.labelHeight(),
                   Justification::centredLeft);
        
        state.offset_ = Y_PORT + theme_.labelHeight();
        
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
            
            auto expired = [this](Time now, Time& stamp) { return isExpired(now, stamp); };
            model.pruneParameters(t, channel_messages.hrccs_, expired);
            model.pruneParameters(t, channel_messages.rpns_, expired);
            model.pruneParameters(t, channel_messages.nrpns_, expired);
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
        g.setColour(theme_.colorSeperator);
        if (metrics.headerWidth() > 0)
            g.drawRect(metrics.x(metrics.headerLeft()), y, metrics.headerWidth(), HEIGHT_SEPARATOR);
    }

    void paintClock(Graphics& g, ChannelPaintState& state, Clock& clock)
    {
        auto show_bpm = !isExpired(state.time_, clock.timeBpm_);
        auto show_start = !isExpired(state.time_, clock.timeStart_);
        auto show_continue = !isExpired(state.time_, clock.timeContinue_);
        auto show_stop = !isExpired(state.time_, clock.timeStop_);
        auto show_transport = show_start || show_continue || show_stop;
        auto show_clock = show_bpm || show_transport;
        if (!show_clock)
        {
            return;
        }
        
        state.offset_ += Y_CLOCK;
        
        int clock_width = state.layout.rowWidthFrom(X_PARAM, X_CLOCK_BPM);
        
        // draw clock header
        g.setColour(theme_.colorData);
        g.setFont(theme_.fontLabel());
        drawRowText(g, String("CLOCK"),
                   state.layout.x(X_CLOCK), state.offset_,
                   state.layout.rowWidthFrom(X_CLOCK), theme_.labelHeight(),
                   Justification::centredLeft);
        
        // draw BPM
        if (show_bpm)
        {
            g.setColour(theme_.colorController);
            g.setFont(theme_.fontLabel());
            drawRowText(g, "BPM",
                       state.layout.x(X_PARAM), state.offset_,
                       clock_width, theme_.labelHeight(),
                       Justification::centredLeft);
            
            g.setColour(theme_.colorData);
            g.setFont(theme_.fontData());
            drawRowText(g, outputBpm(clock.bpm_),
                       state.layout.x(X_PARAM), state.offset_,
                       clock_width, theme_.dataHeight(),
                       Justification::centredRight);
            
            state.offset_ += theme_.labelHeight();
        }
        
        // draw transport
        if (show_transport)
        {
            if (show_start)
            {
                g.setColour(theme_.colorPositive);
                g.setFont(theme_.fontLabel());
                drawRowText(g, "START",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, theme_.labelHeight(),
                           Justification::centredLeft);
            }
            
            if (show_continue)
            {
                g.setColour(theme_.colorPositive);
                g.setFont(theme_.fontLabel());
                drawRowText(g, "CONT",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, theme_.labelHeight(),
                           Justification::centred);
            }
            
            if (show_stop)
            {
                g.setColour(theme_.colorNegative);
                g.setFont(theme_.fontLabel());
                drawRowText(g, "STOP",
                           state.layout.x(X_PARAM), state.offset_,
                           clock_width, theme_.dataHeight(),
                           Justification::centredRight);
            }
            
            state.offset_ += theme_.labelHeight();
        }
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_CLOCK_PADDING;
    }
    
    /** Paints Sysex section. */
    void paintSysex(Graphics& g, ChannelPaintState& state, Sysex& sysex)
    {
        state.offset_ += Y_SYSEX;
        
        int sysex_width = state.layout.rowWidthFrom(X_SYSEX, X_SYSEX_LENGTH);
        
        // draw SysEx header and length
        g.setColour(theme_.colorData);
        g.setFont(theme_.fontLabel());
        drawRowText(g, String("SYSEX"),
                   state.layout.x(X_SYSEX), state.offset_,
                   state.layout.rowWidthFrom(X_SYSEX), theme_.labelHeight(),
                   Justification::centredLeft);
        
        g.setColour(theme_.colorLabel);
        g.setFont(theme_.fontLabel());
        drawRowText(g, output14Bit(sysex.length_),
                   state.layout.x(X_SYSEX), state.offset_,
                   sysex_width, theme_.dataHeight(),
                   Justification::centredRight);
        
        state.offset_ += theme_.labelHeight();
        
        // draw sysex data
        g.setColour(theme_.colorData);
        g.setFont(theme_.fontLabel());
        
        int columns = 1;
        while (columns < SYSEX_DATA_PER_ROW &&
               state.layout.x(X_SYSEX_DATA + (columns + 1) * X_SYSEX_DATA_WIDTH) <= state.layout.availablePixels)
            ++columns;
        
        for (int i = 0; i < Sysex::MAX_SYSEX_DATA && i < sysex.length_;) {
            int i_row = std::min(i + columns, int(Sysex::MAX_SYSEX_DATA));
            
            int data_x = X_SYSEX_DATA;
            for (; i < i_row && i < sysex.length_; ++i) {
                drawRowText(g, output7Bit(sysex.data_[i]),
                           state.layout.x(data_x), state.offset_,
                           state.layout.span(data_x, data_x + X_SYSEX_DATA_WIDTH), theme_.dataHeight(),
                           Justification::centredRight);
                data_x += X_SYSEX_DATA_WIDTH;
            }
            
            state.offset_ += theme_.labelHeight();
        }
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_SYSEX_PADDING;
    }
    
    /** Paints channel header and separator. */
    void paintChannelHeader(Graphics& g, ChannelPaintState& state, ActiveChannel& channel)
    {
        g.setColour(theme_.colorData);
        g.setFont(theme_.fontLabel());
        state.offset_ += Y_CHANNEL;
        drawRowText(g, String("CH ") + output7Bit(channel.number_ + 1),
                   state.layout.x(X_CHANNEL), state.offset_,
                   state.layout.rowWidthFrom(X_CHANNEL), theme_.labelHeight(),
                   Justification::centredLeft);
        
        if (channel.mpeMember_ != MpeMember::mpeNone)
        {
            g.setColour(theme_.colorLabel);
            drawRowText(g, "MPE",
                       state.layout.x(X_CHANNEL_MPE), state.offset_,
                       state.layout.rowWidthFrom(X_CHANNEL_MPE), theme_.labelHeight(),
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
                       state.layout.rowWidthFrom(X_CHANNEL_MPE_TYPE), theme_.labelHeight(),
                       Justification::centredLeft);
        }
        state.offset_ += theme_.labelHeight();
        
        state.offset_ += Y_SEPARATOR;
        drawHeaderLine(g, state.layout, state.offset_);
        state.offset_ += HEIGHT_SEPARATOR + Y_CHANNEL_PADDING;
    }
    
    /** Paints Program Change row. */
    void paintProgramChange(Graphics& g, ChannelPaintState& state, ActiveChannel& channel)
    {
        auto& program_change = channel.programChange_;
        if (!isExpired(state.time_, program_change.current_.time_))
        {
            // write the texts
            
            g.setColour(theme_.colorLabel);
            g.setFont(theme_.fontLabel());
            drawRowText(g, String("PRGM ") + output7Bit(program_change.current_.value_),
                       0, state.offset_ - Y_CHANNEL_PADDING - Y_SEPARATOR - HEIGHT_SEPARATOR - theme_.labelHeight(),
                       state.layout.rowWidthFrom(0, X_PRGM), theme_.labelHeight(),
                       Justification::centredRight);
        }
    }
    
    /** Paints Pitch Bend row and visualization. */
    int paintPitchBend(Graphics& g, ChannelPaintState& state, ActiveChannel& channel)
    {
        int y_offset = state.offset_;
        
        auto pitch_bend = model.graphSnapshot(channel.pitchBend_);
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
            g.setFont(theme_.fontLabel());
            drawRowText(g, "PB",
                       state.layout.x(X_PB), y_offset,
                       pb_width, theme_.labelHeight(),
                       Justification::centredLeft);
            
            g.setColour(theme_.colorData);
            g.setFont(theme_.fontData());
            drawRowText(g, output14Bit(pitch_bend.current_.value_),
                       state.layout.x(X_PB), y_offset,
                       pb_width, theme_.dataHeight(),
                       Justification::centredRight);
            
            y_offset += theme_.labelHeight();
            
            // draw pitchbend indicator
            paintVisualization(g, state, y_offset, pitch_bend, 0x2000, 0x3FFF,
                               true, theme_.colorPositive, theme_.colorNegative,
                               state.layout.x(X_PB), y_offset,
                               pb_width, HEIGHT_INDICATOR + (Y_PB + theme_.labelHeight() + HEIGHT_INDICATOR) * std::max(2, settingsManager_->getSettings().getControlGraphHeight()));
            
        }
        
        return y_offset;
    }
    
    /** Paints RPN, NRPN, or HRCC parameter rows and visualizations. */
    int paintParameters(Graphics& g, ChannelPaintState& state, ParamType type, Parameters& parameters)
    {
        int y_offset = state.offset_;
        
        // Resume by key, never by a live iterator. The MIDI parameter number
        // is at most 14 bits and each step copies only one bounded history.
        int number = -1;
        while (true)
        {
            Parameter param;
            if (!model.nextParameter(parameters, number, param)) break;
            {
                if (!isExpired(state.time_, param.current_.time_))
                {
                    y_offset += Y_PARAM;
                    
                    int param_width = state.layout.rowWidthFrom(X_PARAM, X_PARAM_DATA);
                    
                    // draw the parameter text
                    g.setColour(theme_.colorController);
                    g.setFont(theme_.fontLabel());
                    String name;
                    switch (type)
                    {
                        case PARAM_HRCC: name = "HRCC"; break;
                        case PARAM_RPN: name = "RPN"; break;
                        case PARAM_NRPN: name = "NRPN"; break;
                    }
                    drawRowText(g, name + String(" ") + output14Bit(number),
                               state.layout.x(X_PARAM), y_offset,
                               param_width, theme_.labelHeight(),
                               Justification::centredLeft);
                    
                    // draw the parameter value
                    g.setColour(theme_.colorData);
                    g.setFont(theme_.fontData());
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
                            param_text = String("FTUN ") + String(((param.current_.value_ - 8192) * 100.0) / 8192.0, 2);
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
                    
                    drawRowText(g, param_text,
                               state.layout.x(X_PARAM), y_offset,
                               param_width, theme_.dataHeight(),
                               Justification::centredRight);
                    
                    y_offset += theme_.labelHeight();
                    
                    // draw value indicator
                    paintVisualization(g, state, y_offset, param, 0x2000, 0x3FFF,
                                       bidirectional, colourPositive, colourNegative,
                                       state.layout.x(X_PARAM), y_offset,
                                       param_width, HEIGHT_INDICATOR + (Y_PARAM + theme_.labelHeight() + HEIGHT_INDICATOR) * std::max(2, settingsManager_->getSettings().getControlGraphHeight()));
                }
            }
        }
        
        return y_offset;
    }
    
    /** Paints Note On/Off and Poly Pressure rows. */
    int paintNotes(Graphics& g, ChannelPaintState& state, ActiveChannel& channel)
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
                auto note_off_expired = isExpired(state.time_, note_off.current_.time_);
                auto pressure = model.graphSnapshot(note_on.polyPressure_);
                auto polypressure_expired = isExpired(state.time_, pressure.current_.time_);
                if (!note_on_expired || !polypressure_expired)
                {
                    if (!note_on_expired && note_off_expired)
                    {
                        channel.time_ = state.time_;
                        note_on.current_.time_ = state.time_;
                        notes.time_ = state.time_;
                    }
                    
                    if (y_offset == -1)
                    {
                        y_offset = state.offset_;
                    }
                    
                    y_offset += Y_NOTE;
                    
                    // draw note text
                    
                    auto note_color = !isExpired(state.time_, note_off.current_.time_) ? theme_.colorNegative : theme_.colorPositive;
                    g.setColour(note_color);
                    g.setFont(theme_.fontLabel());
                    drawRowText(g, outputNote(i),
                               state.layout.x(X_NOTE), y_offset,
                               state.layout.span(X_NOTE, X_NOTE_DATA), theme_.labelHeight(),
                               Justification::centredLeft);
                    
                    if (!note_on_expired)
                    {
                        int note_width = state.layout.span(X_ON_OFF, X_NOTE_DATA);
                        g.setColour(theme_.colorLabel);
                        g.setFont(theme_.fontLabel());
                        drawRowText(g, "ON",
                                   state.layout.x(X_ON_OFF), y_offset,
                                   note_width, theme_.labelHeight(),
                                   Justification::centredLeft);
                        
                        g.setColour(theme_.colorData);
                        g.setFont(theme_.fontData());
                        drawRowText(g, output7Bit(note_on.current_.value_),
                                   state.layout.x(X_ON_OFF), y_offset,
                                   note_width, theme_.dataHeight(),
                                   Justification::centredRight);
                        
                        y_offset += theme_.labelHeight();
                        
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
                        g.setFont(theme_.fontLabel());
                        drawRowText(g, "PP",
                                   state.layout.x(X_PP), y_offset,
                                   pp_width, theme_.labelHeight(),
                                   Justification::centredLeft);
                        
                        g.setColour(theme_.colorData);
                        g.setFont(theme_.fontData());
                        drawRowText(g, output7Bit(pressure.current_.value_),
                                   state.layout.x(X_PP), y_offset,
                                   pp_width, theme_.dataHeight(),
                                   Justification::centredRight);
                        
                        y_offset += theme_.labelHeight();
                        
                        // draw polypressure indicator
                        paintVisualization(g, state, y_offset, pressure, 0x40, 0x7f,
                                           false, note_color, note_color,
                                           state.layout.x(X_PP), y_offset,
                                           pp_width, HEIGHT_INDICATOR + (Y_PP + theme_.labelHeight() + HEIGHT_INDICATOR) * settingsManager_->getSettings().getControlGraphHeight());
                        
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
                        g.setFont(theme_.fontLabel());
                        drawRowText(g, outputNote(i),
                                   state.layout.x(X_NOTE), y_offset,
                                   state.layout.span(X_NOTE, X_NOTE_DATA), theme_.labelHeight(),
                                   Justification::centredLeft);
                    }
                    
                    int note_width = state.layout.span(X_ON_OFF, X_NOTE_DATA);
                    g.setColour(theme_.colorLabel);
                    g.setFont(theme_.fontLabel());
                    drawRowText(g, "OFF",
                               state.layout.x(X_ON_OFF), y_offset,
                               note_width, theme_.labelHeight(),
                               Justification::centredLeft);
                    
                    g.setColour(theme_.colorData);
                    g.setFont(theme_.fontData());
                    drawRowText(g, output7Bit(note_off.current_.value_),
                               state.layout.x(X_ON_OFF), y_offset,
                               note_width, theme_.dataHeight(),
                               Justification::centredRight);
                    
                    y_offset += theme_.labelHeight();
                    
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
    int paintControlChanges(Graphics& g, ChannelPaintState& state, ActiveChannel& channel)
    {
        int y_offset = -1;
        
        auto pressure = model.graphSnapshot(channel.channelPressure_);
        if (!isExpired(state.time_, pressure.current_.time_))
        {
            paintControlChangeEntry(g, state, y_offset, String("CP"), pressure);
        }
        
        auto& control_changes = channel.controlChanges_;
        if (!isExpired(state.time_, control_changes.time_))
        {
            for (int i = 0; i < 128; ++i)
            {
                auto cc = model.graphSnapshot(control_changes.controlChange_[i]);
                if (!isExpired(state.time_, cc.current_.time_))
                {
                    paintControlChangeEntry(g, state, y_offset, String("CC ") + output7Bit(i), cc);
                }
            }
        }
        
        return y_offset;
    }
    
    /** Paints a single CC or Pressure row. */
    void paintControlChangeEntry(Graphics& g, ChannelPaintState& state, int& yOffset, const String& label, ChannelMessage& message)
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
        g.setFont(theme_.fontLabel());
        drawRowText(g, label,
                   state.layout.x(left), yOffset,
                   cc_width, theme_.labelHeight(),
                   Justification::centredLeft);
        
        g.setColour(theme_.colorData);
        g.setFont(theme_.fontData());
        drawRowText(g, output7Bit(message.current_.value_),
                   state.layout.x(left), yOffset,
                   cc_width, theme_.dataHeight(),
                   Justification::centredRight);
        
        yOffset += theme_.labelHeight();
        
        // draw value indicator
        paintVisualization(g, state, yOffset, message, 0x40, 0x7f,
                           false, theme_.colorController, theme_.colorController,
                           state.layout.x(left), yOffset,
                           cc_width, HEIGHT_INDICATOR + (Y_CC + theme_.labelHeight() + HEIGHT_INDICATOR) * settingsManager_->getSettings().getControlGraphHeight());
    }
    
    /** Paints mini-graph/bar for current value/history. */
    void paintVisualization(Graphics& g, ChannelPaintState& state, int& yOffset, ChannelMessage& message, int centerValue, int maxValue,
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
            g.fillRect(graphLeft, graphTop,
                       graphWidth, graphHeight);
            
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
    
    void paintGraphEntry(Graphics& g, TimedValue& tv, int64 graph_t, int& graphTotalWidth, int centerValue, int maxValue,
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
                g.setColour(theme_.colorSeperator);
                g.fillRect(graphLeft, graphTop + graph_entry_range,
                           graphWidth, HEIGHT_INDICATOR);
                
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
            
            if (graph_entry_height > 0)
                g.fillRect(graph_entry_left, graph_entry_top, graph_entry_width, graph_entry_height);
            graphTotalWidth += graph_entry_width;
        }
    }
    
    bool isExpired(const Time& currentTime, Time& messageTime)
    {
        if (messageTime.toMilliseconds() == 0)
        {
            return true;
        }
        auto delay = settingsManager_->getSettings().getTimeoutDelay();
        if (delay == 0)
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
            return MidiMessage::getMidiNoteName(noteNumber, true, true, octave);
        }
    }
    
    String outputBpm(double bpm)
    {
        return String(bpm, 1);
    }
    
};

struct MidiDeviceComponent::Pimpl : public MidiInputCallback
{
    MidiDeviceComponent* const owner_;
    SettingsManager* const settingsManager_;
    Theme& theme_;
    MidiDeviceInfo deviceInfo_;
    DeviceState model;
    DevicePainter painter { model, owner_, settingsManager_, theme_, {}, 0 };
    Time lastRender_;
    std::unique_ptr<MidiInput> midiIn_;

    Pimpl(MidiDeviceComponent* owner, SettingsManager* manager, const String& name) :
    owner_(owner),
    settingsManager_(manager),
    theme_(manager->getSettings().getTheme()),
    deviceInfo_({ name, ""})
    {
    }
    
    Pimpl(MidiDeviceComponent* owner, SettingsManager* manager, const MidiDeviceInfo info) :
    owner_(owner),
    settingsManager_(manager),
    theme_(manager->getSettings().getTheme()),
    deviceInfo_(info)
    {
        auto midi_input = MidiInput::openDevice(info.identifier, this);
        if (midi_input != nullptr)
        {
            midi_input->start();
            midiIn_.swap(midi_input);
        }
#if SHOW_TEST_DATA
        model.showTestData(deviceInfo_);
#endif
    }
    
    ~Pimpl() override { midiIn_.reset(); }

    void handleIncomingMidiMessage(MidiInput* source, const MidiMessage& msg) override
    {
        model.handleIncomingMidiMessage(source, msg);
    }

    int getStandardWidth() const { return sm::getStandardWidth(); }
    int getVisibleHeight() const { return painter.getVisibleHeight(); }
    void resized() { model.dirty_ = true; }
    void setPaused(bool paused) { model.setPaused(paused); }
    void resetChannelData() { model.resetChannelData(); }
    void paint(Graphics& g) { painter.paint(g, deviceInfo_, midiIn_ != nullptr); }

    void render()
    {
        const auto t = Time::getCurrentTime();
        
        bool expected = true;
        if (model.dirty_.compare_exchange_strong(expected, false) || (t - lastRender_).inMilliseconds() >= graphUnitMs)
        {
            lastRender_ = t;
            owner_->repaint();
        }
    }
    
    bool isInterestedInFileDrag(const StringArray& files)
    {
        for (auto file : files)
        {
            if (file.endsWith(".svg"))
            {
                return true;
            }
        }
        
        return false;
    }
    
    void filesDropped(const StringArray& files, int, int)
    {
        for (auto file : files)
        {
            theme_.parseXml(File(file).loadFileAsString());
        }
        
        owner_->getParentComponent()->repaint();
        
        settingsManager_->storeSettings();
    }
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
};

/**
 * @class MidiDeviceComponent
 * @brief UI component for a single MIDI device.
 */

/** Constructor for a virtual or named MIDI device. */
MidiDeviceComponent::MidiDeviceComponent(SettingsManager* manager, const String& name) : pimpl_(new Pimpl(this, manager, name)) {}
/** Constructor for a MIDI device with detailed info. */
MidiDeviceComponent::MidiDeviceComponent(SettingsManager* manager, const MidiDeviceInfo& info) : pimpl_(new Pimpl(this, manager, info)) {}
/** Destructor. */
MidiDeviceComponent::~MidiDeviceComponent() = default;

/** Returns standard device width, DPI-aware. */
int MidiDeviceComponent::getStandardWidth() const   { return pimpl_->getStandardWidth(); }
/** Returns visible height of this device's UI. */
int MidiDeviceComponent::getVisibleHeight() const   { return pimpl_->getVisibleHeight(); }

/** Repaints the device UI. */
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
void MidiDeviceComponent::handleIncomingMidiMessage(const MidiMessage& m)   { pimpl_->handleIncomingMidiMessage(nullptr, m); };
/** Accepts drag-and-drop for SVG themes. */
bool MidiDeviceComponent::isInterestedInFileDrag(const StringArray& f)      { return pimpl_->isInterestedInFileDrag(f); }
/** Handles dropped files (e.g. SVG theme import). */
void MidiDeviceComponent::filesDropped(const StringArray& f, int x, int y)  { pimpl_->filesDropped(f, x, y); }
}
