// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"
#include "MidiDeviceComponent.h"
#include "DpiScaling.h"
#include "DeviceState.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <thread>
#if JUCE_LINUX
#include <time.h>
#endif

using namespace showmidi;
using SteadyClock = std::chrono::steady_clock;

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

static long residentKiB()
{
#if JUCE_LINUX
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status, line))
        if (line.compare(0, 6, "VmRSS:") == 0)
            return std::stol(line.substr(6));
#endif
    return -1;
}

static long long threadCpuNs()
{
#if JUCE_LINUX
    timespec t {};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t) == 0)
        return static_cast<long long>(t.tv_sec) * 1000000000LL + t.tv_nsec;
#endif
    return -1;
}

// Advance the model clock without sleeping. No painting occurs during the burst.
static void sustainedHistory()
{
    auto state = std::make_unique<DeviceState>();
    const auto initial = residentKiB();
    constexpr int rows = 16 * 8;
    for (int tick = 0; tick < 1024; ++tick)
    {
        const Time now(1000000 + tick * graphUnitMs);
        for (int channel = 1; channel <= 16; ++channel)
            for (int cc = 70; cc < 78; ++cc)
                state->apply(MidiMessage::controllerEvent(channel, cc, tick % 128), now);
        if (tick == 255) state->setPaused(true);
        if (tick == 511) state->setPaused(false);
        if (tick == 255 || tick == 511 || tick == 767 || tick == 1023)
            std::cout << "tick=" << tick << " rss KiB=" << residentKiB() << std::endl;
    }
    std::size_t count = 0, capacity = 0;
    for (auto& channel : state->channels_.channel_)
        for (int cc = 70; cc < 78; ++cc)
        {
            auto& message = channel.controlChanges_.controlChange_[cc];
            check(message.history_.size() <= graphCapacity, "history exceeded cap");
            check(message.current_.value_ == 127, "latest value lost");
            count += message.history_.size();
            capacity += message.history_.capacity();
        }
    check(count >= rows * (graphCapacity - 2), "history did not reach steady state");
    std::cout << "initial rss KiB=" << initial << " samples=" << count
              << " allocated slots=" << capacity << " slot bytes=" << sizeof(TimedValue) << std::endl;
    state->resetChannelData();
    std::size_t remaining = 0, retained = 0;
    for (auto& channel : state->channels_.channel_)
        for (int cc = 70; cc < 78; ++cc)
        {
            auto& history = channel.controlChanges_.controlChange_[cc].history_;
            remaining += history.size();
            retained += history.capacity();
        }
    check(remaining == 0, "reset retained samples");
    check(retained == 0, "reset retained allocation");
    std::cout << "reset retained slots=" << retained << " rss KiB=" << residentKiB() << std::endl;
    state.reset();
    std::cout << "destroyed rss KiB=" << residentKiB() << std::endl;
}

int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    if (argc > 1 && std::string(argv[1]) == "--sustained")
    {
        sustainedHistory();
        return 0;
    }
    const bool soak = argc > 1 && std::string(argv[1]) == "--soak";
    const bool timing = argc > 1 && std::string(argv[1]) == "--timing";
    const bool graphs = argc > 1 && std::string(argv[1]) == "--graphs";
    const bool graphTiming = soak || (argc > 1 && std::string(argv[1]) == "--graph-timing");
    const bool reuse = argc > 1 && (std::string(argv[1]) == "--reuse"
                                  || std::string(argv[1]) == "--reuse-graph");
    if (graphs && argc > 3)
        Desktop::getInstance().setGlobalScaleFactor(String(argv[3]).getFloatValue());
    else if (argc > 2 && !graphs)
        Desktop::getInstance().setGlobalScaleFactor(String(argv[2]).getFloatValue());
    for (auto& d : Desktop::getInstance().getDisplays().displays)
        std::cout << "display " << d.totalArea.toString() << " scale=" << d.scale << std::endl;
    // Desktop component bounds are logical. Rasterise at the requested scale
    // for timing comparisons, including the reused-image path.
    const float raster = graphs && argc > 3 ? String(argv[3]).getFloatValue()
        : (argc > 2 && !graphs ? String(argv[2]).getFloatValue() : 1.0f);
    check(raster >= 0.25f && raster <= 4.0f, "invalid raster scale");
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
        if (argc > 1 && !timing && !graphs && !reuse && !graphTiming)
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
            auto image = view->createComponentSnapshot(view->getLocalBounds(), true, raster);
            FileOutputStream out(File::getCurrentWorkingDirectory().getChildFile(argv[1]));
            check(out.openedOk() && out.setPosition(0) && out.truncate().wasOk()
                  && PNGImageFormat().writeImageToStream(image, out), "snapshot write");
            view->resetChannelData();
        }
        if (graphs)
        {
            check(argc > 2, "missing graph output directory");
            const auto directory = File::getCurrentWorkingDirectory().getChildFile(argv[2]);
            check(directory.createDirectory().wasOk(), "graph output directory");
            // Capture the component's full graph rows even at a short logical viewport.
            view->setSize(view->getWidth(), std::max(view->getHeight(), 800));
            p.getSettings().setTimeoutDelay(0);
            p.getSettings().setControlGraphHeight(2);
            for (int i = 0; i < 12; ++i)
            {
                view->handleIncomingMidiMessage(MidiMessage::controllerEvent(1, 74, (i * 11) % 128));
                view->handleIncomingMidiMessage(MidiMessage::pitchWheel(1, (i * 1300) % 16384));
                std::this_thread::sleep_for(std::chrono::milliseconds(55));
            }
            for (auto mode : {visualizationBar, visualizationGraph})
            {
                p.getSettings().setVisualization(mode);
                view->render();
                auto image = view->createComponentSnapshot(view->getLocalBounds(), true, raster);
                FileOutputStream out(directory.getChildFile(mode == visualizationBar ? "bar.png" : "graph.png"));
                check(out.openedOk() && out.setPosition(0) && out.truncate().wasOk()
                      && PNGImageFormat().writeImageToStream(image, out), "graph snapshot");
            }
            view->resetChannelData();
        }
        if (graphTiming || (reuse && std::string(argv[1]) == "--reuse-graph"))
        {
            p.getSettings().setVisualization(visualizationGraph);
            p.getSettings().setTimeoutDelay(0);
        }
        std::vector<long long> blocks, frames, drains;
        std::vector<long long> snapshotCpu;
        Image reusedImage(Image::ARGB, roundToInt(view->getWidth() * raster),
                          roundToInt(view->getHeight() * raster), true);
        const auto epoch = SteadyClock::now();
        for (int i = 0; i < (soak ? 1800 : 1000); ++i)
        {
            if (soak)
            {
                std::this_thread::sleep_until(epoch + std::chrono::microseconds(i * 1000000LL / 30));
                if (i % 300 == 0) std::cout << "frame=" << i << " rss KiB=" << residentKiB() << std::endl;
            }
            if (i == 250 || i == 500) view->setPaused(i == 250);
            const auto start = SteadyClock::now();
            p.processBlock(audio,midi);
            const auto end = SteadyClock::now();
            view->render();
            const auto drained = SteadyClock::now();
            const auto cpuStart = threadCpuNs();
            Image image;
            if (reuse)
            {
                reusedImage.clear(reusedImage.getBounds());
                Graphics graphics(reusedImage);
                graphics.addTransform(AffineTransform::scale(raster));
                view->paintEntireComponent(graphics, true);
            }
            else
            {
                image = view->createComponentSnapshot(view->getLocalBounds(), true, raster);
            }
            const auto cpuEnd = threadCpuNs();
            const auto painted = SteadyClock::now();
            snapshotCpu.push_back(cpuEnd < 0 || cpuStart < 0 ? -1 : cpuEnd - cpuStart);
            drains.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(drained-end).count());
            blocks.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count());
            frames.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(painted-end).count());
        }
        if (timing || graphs || reuse || graphTiming)
        {
            for (std::size_t i = 0; i < frames.size(); ++i)
                if (frames[i] >= 1000000)
                    std::cout << "slow frame=" << i << " wall ns=" << frames[i]
                              << " drain ns=" << drains[i] << " snapshot thread CPU ns=" << snapshotCpu[i] << std::endl;
        }
        if (soak) std::cout << "end rss KiB=" << residentKiB() << std::endl;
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
