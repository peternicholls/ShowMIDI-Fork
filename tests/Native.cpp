// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"
#include "MidiDeviceComponent.h"
#include "DpiScaling.h"
#include <chrono>
#include <iostream>
#include <thread>

using namespace showmidi;
using Clock = std::chrono::steady_clock;

static void check(bool ok, const char* message)
{
    if (!ok) { std::cerr << message << std::endl; std::exit(1); }
}

static MidiDeviceComponent* findMonitor(Component& parent)
{
    if (auto* monitor = dynamic_cast<MidiDeviceComponent*>(&parent)) return monitor;
    for (auto* child : parent.getChildren())
        if (auto* result = findMonitor(*child)) return result;
    return nullptr;
}

static void report(const char* label, std::vector<long long>& times)
{
    auto peak = std::max_element(times.begin(), times.end());
    std::cout << label << " peak index=" << (peak-times.begin()) << " first=" << times.front() << " ";
    std::sort(times.begin(), times.end());
    std::cout << label << " ns p95=" << times[(times.size()*95-1)/100]
              << " max=" << times.back() << std::endl;
}

int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 2)
        Desktop::getInstance().setGlobalScaleFactor(String(argv[2]).getFloatValue());
    for (auto& d : Desktop::getInstance().getDisplays().displays)
        std::cout << "display " << d.totalArea.toString() << " scale=" << d.scale << std::endl;
    auto processor = std::make_unique<ShowMIDIPluginAudioProcessor>();
    auto& p = *processor;
    p.prepareToPlay(48000, 512);
    auto& theme = p.getSettings().getTheme();
    theme = THEME_DARK;
    auto xml = theme.generateXml();
    check(!theme.parseXml("<svg><g id='label' fill='#ffee00'/><g id='track' fill='#bad'/></svg>")
          && theme.generateXml() == xml, "bad import changed theme");
    MemoryBlock saved;
    p.getStateInformation(saved);
    theme.randomize();
    p.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    check(theme.generateXml() == xml, "state round trip");

    AudioBuffer<float> audio(2,512);
    audio.clear();
    MidiBuffer midi;
    for (int i = 0; i < 160; ++i)
    {
        const int ch = 1 + i % 16;
        const int value = i % 128;
        switch ((i / 16) % 4)
        {
            case 0: midi.addEvent(MidiMessage::controllerEvent(ch, 1, value), i); break;
            case 1: midi.addEvent(MidiMessage::pitchWheel(ch, value*128), i); break;
            case 2: midi.addEvent(MidiMessage::channelPressureChange(ch, value), i); break;
            case 3: midi.addEvent(MidiMessage::noteOn(ch, 60, (uint8)100), i); break;
        }
    }
    const auto expected = midi.data;
    {
        std::unique_ptr<AudioProcessorEditor> editor(p.createEditorIfNeeded());
        auto* view = findMonitor(*editor);
        check(view != nullptr, "missing device");
        std::cout << "editor " << editor->getBounds().toString() << " device "
                  << view->getBounds().toString() << " scale=" << sm::dpiScale() << std::endl;
        check(editor->getWidth() >= editor->getConstrainer()->getMinimumWidth(), "initial width");
        editor->setSize(editor->getWidth()+40, editor->getHeight()+80);
        check(view->findParentComponentOfClass<Viewport>()->getWidth() >= view->getWidth()+40,
              "viewport resize");
        const uint8 bytes[] = {1,2,3,4,5,6,7,8,9,10,11,12};
        view->handleIncomingMidiMessage(MidiMessage::createSysExMessage(bytes, sizeof bytes));
        view->handleIncomingMidiMessage(MidiMessage::midiStart());
        if (argc > 1)
        {
            // RPN 6 selects an MPE lower zone with one member.
            for (auto msg : {MidiMessage::controllerEvent(1,101,0),
                             MidiMessage::controllerEvent(1,100,6),
                             MidiMessage::controllerEvent(1,6,1),
                             MidiMessage::controllerEvent(1,74,80),
                             MidiMessage::noteOn(1,60,(uint8)100),
                             MidiMessage::pitchWheel(1,9200)})
                view->handleIncomingMidiMessage(msg);
            view->render();
            auto image = view->createComponentSnapshot(view->getLocalBounds());
            FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile(argv[1]));
            check(out.openedOk() && out.setPosition(0) && out.truncate().wasOk()
                  && PNGImageFormat().writeImageToStream(image, out), "snapshot write");
            view->resetChannelData();
        }
        std::vector<long long> blocks, frames, drains;
        for (int i = 0; i < 1000; ++i)
        {
            if (i == 250 || i == 500) view->setPaused(i == 250);
            const auto start = Clock::now();
            p.processBlock(audio,midi);
            const auto end = Clock::now();
            view->render();
            const auto drained = Clock::now();
            auto image = view->createComponentSnapshot(view->getLocalBounds());
            const auto painted = Clock::now();
            drains.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(drained-end).count());
            blocks.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count());
            frames.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(painted-end).count());
        }
        report("block",blocks);
        report("drain",drains);
        report("drain+snapshot",frames);
        check(midi.data == expected && !p.displayQueue().dropped(), "delivery or display loss");
        view->resetChannelData();
        p.editorBeingDeleted(editor.get());
    }
    std::atomic<bool> running {true};
    std::atomic<int> calls {0};
    std::thread producer([&] {
        while (running.load())
        {
            p.processBlock(audio, midi);
            ++calls;
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    });
    for (int i = 0; i < 100; ++i)
    {
        std::unique_ptr<AudioProcessorEditor> editor(p.createEditorIfNeeded());
        auto* view = findMonitor(*editor);
        view->render();
        view->resetChannelData();
        p.editorBeingDeleted(editor.get());
        editor.reset();
        check(!p.displayQueue().session(), "session after destruction");
    }
    running = false;
    producer.join();
    check(calls > 0 && midi.data == expected, "concurrent pass-through");
    p.releaseResources();
    std::cout << "100 editor cycles, concurrent blocks=" << calls << std::endl;
}
