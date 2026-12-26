// SPDX-License-Identifier: GPL-3.0-or-later
// MIDI model extracted from ShowMIDI, Copyright 2023 Uwyn LLC.
#pragma once
#include <JuceHeader.h>
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <vector>
#include "ChannelState.h"
#include "GraphHistory.h"
#include "MidiDisplayQueue.h"

namespace showmidi
{
// MIDI ingestion and history ownership are independent of Graphics.
struct DeviceState
{
    bool dirty_ { true };
    bool paused_ { false };
    ActiveChannels channels_;
    Time lastActivity_;
    std::deque<double> midiTimeStamps_;
    double averageBpm_ = 0, averageTime_ = 0, jumpTime_ = 0, crossingTime_ = 0;
    Time pausedTime_;
    ActiveChannels pausedChannels_;

    void resetClock()
    {
        midiTimeStamps_.clear();
        averageBpm_ = averageTime_ = jumpTime_ = crossingTime_ = 0;
    }

    void showTestData(MidiDeviceInfo& deviceInfo_)
    {
        const auto t = Time::getCurrentTime();

        deviceInfo_ = {"MIDI Instrument Name", deviceInfo_.identifier};

        auto& sysex = channels_.sysex_;
        sysex.time_ = t;
        sysex.length_ = 0xC;
        constexpr uint8_t data[] = {
            0x1, 0x2, 0xA, 0x7F, 0x0, 0xFE, 0x0, 0xAA, 0x1, 0x7E,
            0x1, 0x2, 0xA, 0x7F, 0x0, 0xFE, 0x0, 0xAA, 0x1, 0x7E};
        std::memset(sysex.data_, 0, sizeof sysex.data_);
        std::memcpy(sysex.data_, data, std::min(sizeof data, sizeof sysex.data_));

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
    void apply(const MidiMessage& msg, Time t)
    {

        lastActivity_ = t;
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
            const double seconds = msg.getTimeStamp();
            if (!std::isfinite(seconds)) return;
            if (!midiTimeStamps_.empty())
            {
                const auto gap = seconds - midiTimeStamps_.back();
                if (gap == 0) return;
                if (gap < 0 || gap > config::clockGapSeconds) resetClock();
            }
            midiTimeStamps_.push_back(seconds);
            if (midiTimeStamps_.size() > config::clockWindow) midiTimeStamps_.pop_front();
            if (midiTimeStamps_.size() <= config::clockReadySamples) return;

            // Reject stalled or burst-delivered intervals, never absolute timestamps.
            const double mean = (seconds - midiTimeStamps_.front()) / (midiTimeStamps_.size() - 1);
            double sum = 0;
            size_t count = 0;
            for (size_t i = 1; i < midiTimeStamps_.size(); ++i)
            {
                const double interval = midiTimeStamps_[i] - midiTimeStamps_[i - 1];
                if (std::abs(interval - mean) <= mean * config::clockTolerance)
                {
                    sum += interval;
                    ++count;
                }
            }
            if (count < config::clockReadySamples || sum <= 0) return;
            const auto bpm = std::clamp(60.0 * count / (24.0 * sum), config::minBpm, config::maxBpm);
            auto& clock = channels_.clock_;
            const double dt = seconds - averageTime_;
            const bool jump = std::abs(bpm - clock.bpm_) >= std::max(config::clockJumpBpm, bpm * config::clockJumpFraction);
            if (averageTime_ == 0 || dt > config::clockGapSeconds || jump)
            {
                averageBpm_ = bpm;
                if (jump) jumpTime_ = seconds;
            }
            else
            {
                const bool correcting = seconds - jumpTime_ < config::clockJumpWindow && std::abs(averageBpm_ - clock.bpm_) >= config::clockCorrection;
                averageBpm_ += std::min(1.0, dt / (correcting ? config::clockCorrectionSeconds : 1.0)) * (bpm - averageBpm_);
            }
            averageTime_ = seconds;
            if ((t - clock.timeBpm_).inSeconds() > config::bpmUpdateSeconds)
            {
                clock.timeBpm_ = t;
                dirty_ = true;
            }
            // Require a sustained crossing before changing by a single BPM.
            if (std::abs(averageBpm_ - clock.bpm_) < config::clockHysteresis)
                crossingTime_ = 0;
            else
            {
                const auto target = std::round(averageBpm_);
                if (std::abs(target - clock.bpm_) >= 2 || (crossingTime_ != 0 && seconds - crossingTime_ >= config::clockHoldSeconds))
                {
                    crossingTime_ = 0;
                    clock.bpm_ = target;
                    clock.timeBpm_ = t;
                    dirty_ = true;
                }
                else if (crossingTime_ == 0) crossingTime_ = seconds;
            }
            return;
        }
        else if (msg.isSongPositionPointer())
        {
            channels_.clock_.timeSpp_ = t;
            channels_.clock_.spp_ = msg.getSongPositionPointerMidiBeat();
            dirty_ = true;
            return;
        }
        else if (msg.isMidiStart())
        {
            channels_.clock_.timeStart_ = t;
            resetClock();
            dirty_ = true;
            return;
        }
        else if (msg.isMidiContinue())
        {
            channels_.clock_.timeContinue_ = t;
            resetClock();
            dirty_ = true;
            return;
        }
        else if (msg.isMidiStop())
        {
            channels_.clock_.timeStop_ = t;
            resetClock();
            dirty_ = true;
            return;
        }

        if (msg.getChannel() <= 0)
        {
            return;
        }

        ChannelMessage* channel_message = nullptr;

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
            collectHistory(channel_message);
            channel_message->current_.value_ = msg.getChannelPressureValue();
        }
        else if (msg.isPitchWheel())
        {
            channel_message = &channel.pitchBend_;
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

    void collectHistory(ChannelMessage* message)
    {
        if (message->current_.time_.toMilliseconds() > 0)
        {
            recordGraphSample(message->history_, message->current_,
                              [](const TimedValue& value) { return value.time_.toMilliseconds(); });
        }
    }

    void apply(const DisplayEvent& event)
    {
        const auto status = event.bytes[0];
        const Time arrival(event.arrivalMs);
        lastActivity_ = arrival;
        if (status == 0xf0)
        {
            static_assert(Sysex::MAX_SYSEX_DATA == DisplayEvent::preview);
            auto& sysex = channels_.sysex_;
            sysex.time_ = arrival;
            sysex.length_ = std::max(0, event.size - 2);
            std::memset(sysex.data_, 0, sizeof sysex.data_);
            std::memcpy(sysex.data_, event.bytes + 1,
                        std::min(sysex.length_, DisplayEvent::preview));
            dirty_ = true;
            return;
        }
        if (status < 0x80 || event.size > 3) return;
        if (status < 0xf0 || status == 0xf2)
        {
            const int expected = status >= 0xc0 && status < 0xe0 ? 2 : 3;
            if (event.size != expected || event.bytes[1] > 127 ||
                (expected == 3 && event.bytes[2] > 127)) return;
        }
        else if (event.size != 1 || (status != 0xf8 && status != 0xfa && status != 0xfb && status != 0xfc))
            return;
        apply(MidiMessage(event.bytes, event.size, event.timestamp), arrival);
    }

    void setPaused(bool paused)
    {
        if (paused)
        {
            pausedTime_ = Time::getCurrentTime();
            pausedChannels_ = channels_;
        }

        dirty_ = true;
        paused_ = paused;
    }

    void resetChannelData()
    {
        channels_.reset();
        pausedChannels_.reset();
        lastActivity_ = Time();
        resetClock();
        dirty_ = true;
    }


    void prepareFrame(Time now, int timeout)
    {
        if (paused_) return;
        auto expired = [timeout](Time t, const Time& stamp)
        {
            return stamp.toMilliseconds() == 0 ||
                   (timeout != config::timeoutNever && (t - stamp).inSeconds() > timeout);
        };
        for (auto& channel : channels_.channel_)
        {
            pruneParameters(now, channel.hrccs_, expired);
            pruneParameters(now, channel.rpns_, expired);
            pruneParameters(now, channel.nrpns_, expired);
            auto& notes = channel.notes_;
            if (expired(now, notes.time_)) continue;
            for (int i = 0; i < 128; ++i)
            {
                auto& on = notes.noteOn_[i].current_.time_;
                if (!expired(now, on) && expired(now, notes.noteOff_[i].current_.time_))
                    channel.time_ = notes.time_ = on = now;
            }
        }
    }

    template<class Expired>
    void pruneParameters(Time t, Parameters& params, Expired isExpired)
    {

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
}
