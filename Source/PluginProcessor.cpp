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
#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace showmidi
{
    ShowMIDIPluginAudioProcessor::ShowMIDIPluginAudioProcessor() : AudioProcessor(
#if JUCE_MAC && JUCE_MAJOR_VERSION == 7
        // The JUCE 7 AU wrapper creates a stereo timing bus for MIDI effects
        // but derives supported channel counts from the processor.
        PluginHostType::getPluginLoadedAs() == wrapperType_AudioUnit
            ? BusesProperties().withOutput("Timing", AudioChannelSet::stereo(), true)
            :
#endif
        BusesProperties())
    {
        cacheState();
    }
    
    ShowMIDIPluginAudioProcessor::~ShowMIDIPluginAudioProcessor()
    {
        cancelPendingUpdate();
    }
    
    const String ShowMIDIPluginAudioProcessor::getName() const
    {
        return JucePlugin_Name;
    }
    
    bool ShowMIDIPluginAudioProcessor::acceptsMidi() const
    {
        return true;
    }
    
    bool ShowMIDIPluginAudioProcessor::producesMidi() const
    {
        return true;
    }
    
    bool ShowMIDIPluginAudioProcessor::isMidiEffect() const
    {
        return true;
    }
    
    double ShowMIDIPluginAudioProcessor::getTailLengthSeconds() const
    {
        return 0.0;
    }
    
    int ShowMIDIPluginAudioProcessor::getNumPrograms()
    {
        return 1;
    }
    
    int ShowMIDIPluginAudioProcessor::getCurrentProgram()
    {
        return 0;
    }
    
    void ShowMIDIPluginAudioProcessor::setCurrentProgram(int)
    {
    }
    
    const String ShowMIDIPluginAudioProcessor::getProgramName(int)
    {
        return {};
    }

    void ShowMIDIPluginAudioProcessor::changeProgramName(int, const String&)
    {
    }

    void ShowMIDIPluginAudioProcessor::prepareToPlay(double sampleRate, int)
    {
        secondsPerSample_ = sampleRate > 0 ? 1.0 / sampleRate : 0;
        processedSamples_ = 0;
    }

    void ShowMIDIPluginAudioProcessor::releaseResources()
    {
    }

    void ShowMIDIPluginAudioProcessor::processBlock(AudioBuffer<float>& audio, MidiBuffer& midiMessages)
    {
        ScopedNoDenormals noDenormals;
#if JUCE_MAC && JUCE_MAJOR_VERSION == 7
        if (wrapperType == wrapperType_AudioUnit) audio.clear();
#endif
        
        // Host MIDI offsets restart each block. Advance even through silent blocks.
        const auto blockStart = processedSamples_;
        processedSamples_ += audio.getNumSamples();
        const auto session = displayQueue_.session();
        if (!session || midiMessages.isEmpty()) return;
        const auto arrival = Time::currentTimeMillis();
        for (const MidiMessageMetadata metadata : midiMessages)
            displayQueue_.push(session, metadata.data, metadata.numBytes,
                               (blockStart + metadata.samplePosition) * secondsPerSample_, arrival);
    }
    
    bool ShowMIDIPluginAudioProcessor::hasEditor() const
    {
        return true;
    }
    
    AudioProcessorEditor* ShowMIDIPluginAudioProcessor::createEditor()
    {
        // A host may have restored state on a worker immediately before opening.
        handleAsyncUpdate();
        return new ShowMIDIPluginAudioProcessorEditor(this);
    }
    
    void ShowMIDIPluginAudioProcessor::cacheState()
    {
        settings_.storeTheme();
        MemoryBlock state;
        if (auto xml = settings_.getValueTree().createXml())
            copyXmlToBinary(*xml, state);
        const ScopedLock lock(stateLock_);
        cachedState_ = std::move(state);
    }

    void ShowMIDIPluginAudioProcessor::notifySettingsChanged()
    {
        jassert(MessageManager::getInstance()->isThisTheMessageThread());
        cacheState();
        sendChangeMessage();
    }

    void ShowMIDIPluginAudioProcessor::getStateInformation(MemoryBlock& destData)
    {
        // Include direct message-thread edits, including a picker preview.
        auto* messages = MessageManager::getInstanceWithoutCreating();
        if (messages && messages->isThisTheMessageThread()) cacheState();
        const ScopedLock lock(stateLock_);
        destData = pendingState_.getSize() ? pendingState_ : cachedState_;
    }

    void ShowMIDIPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
    {
        if (!data || sizeInBytes <= 0) return;
        const auto xml = getXmlFromBinary(data, sizeInBytes);
        if (!xml || !xml->hasTagName(ProjectInfo::projectName)) return;
        {
            const ScopedLock lock(stateLock_);
            pendingState_.replaceAll(data, static_cast<size_t>(sizeInBytes));
            ++pendingGeneration_;
        }
        auto* messages = MessageManager::getInstanceWithoutCreating();
        if (messages && messages->isThisTheMessageThread())
            handleAsyncUpdate();
        else
            triggerAsyncUpdate();
    }

    void ShowMIDIPluginAudioProcessor::handleAsyncUpdate()
    {
        MemoryBlock state;
        std::uint64_t generation;
        {
            const ScopedLock lock(stateLock_);
            if (!pendingState_.getSize()) return;
            state = pendingState_;
            generation = pendingGeneration_;
        }
        if (auto xml = getXmlFromBinary(state.getData(), static_cast<int>(state.getSize())))
        {
            auto tree = ValueTree::fromXml(*xml);
            if (tree.isValid() && tree.hasType(settings_.getValueTree().getType()))
            {
                settings_.copyValueTree(tree);
                notifySettingsChanged();
            }
        }
        const ScopedLock lock(stateLock_);
        if (generation == pendingGeneration_) pendingState_.reset();
    }

    PluginSettings& ShowMIDIPluginAudioProcessor::getSettings()
    {
        return settings_;
    }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new showmidi::ShowMIDIPluginAudioProcessor();
}
