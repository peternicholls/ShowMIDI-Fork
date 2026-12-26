// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginProcessor.h"
#include "DeviceState.h"
#include "SettingsComponent.h"
#include "MidiDeviceComponent.h"
#include "DpiScaling.h"
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>

using namespace showmidi;

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL " << message << std::endl;
        std::exit(1);
    }
}

MidiDeviceComponent* findDevice(Component& component)
{
    if (auto* device = dynamic_cast<MidiDeviceComponent*>(&component))
        return device;
    for (auto* child : component.getChildren())
        if (auto* device = findDevice(*child))
            return device;
    return nullptr;
}

SettingsComponent* findSettings(Component& component)
{
    if (auto* settings = dynamic_cast<SettingsComponent*>(&component)) return settings;
    for (auto* child : component.getChildren())
        if (auto* settings = findSettings(*child)) return settings;
    return nullptr;
}

void checkHostClock()
{
    ShowMIDIPluginAudioProcessor processor;
    processor.prepareToPlay(48000, 512);
    auto& queue = processor.displayQueue();
    const auto token = queue.attach();
    auto state = std::make_unique<DeviceState>();
    AudioBuffer<float> audio(2, 512);
    audio.clear();
    int next = 0, received = 0;
    for (int start = 0; start < 480000; start += 512)
    {
        MidiBuffer midi;
        if (next < start + 512 && next < 480000)
        {
            midi.addEvent(MidiMessage::midiClock(), next - start);
            next += 1000;
        }
        const auto original = midi.data;
        processor.processBlock(audio, midi);
        require(midi.data == original, "clock changed host MIDI");
        require(queue.drain(token, [&](const DisplayEvent& e)
        {
            require(std::abs(e.timestamp - received / 48.0) < 1e-8, "clock time across blocks");
            ++received;
            state->apply(e);
        }), "clock queue overflow");
    }
    require(received == 480 && state->channels_.clock_.bpm_ == 120, "120 BPM through host blocks");
    queue.detach(token);
    processor.releaseResources();
    std::cout << "480 ticks across 512-sample blocks at 48 kHz yielded 120 BPM" << std::endl;
}

uint64_t fingerprint(const Image& image)
{
    uint64_t hash = 1469598103934665603ULL;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            hash = (hash ^ image.getPixelAt(x, y).getARGB()) * 1099511628211ULL;
    return hash;
}

class TestWindow final : public DocumentWindow
{
public:
    TestWindow() : DocumentWindow("ShowMIDI display regression", Colours::black, 0) {}
    void paintOverChildren(Graphics& g) override
    {
        DocumentWindow::paintOverChildren(g);
        backingScale = g.getInternalContext().getPhysicalPixelScaleFactor();
    }

    float backingScale = 0;
    void closeButtonPressed() override { MessageManager::getInstance()->stopDispatchLoop(); }
};

class DisplayTest final : private Timer
{
public:
    explicit DisplayTest(File output) : output_(std::move(output))
    {
        auto& displays = Desktop::getInstance().getDisplays();
        for (const auto& display : displays.displays)
        {
            std::cout << "display " << display.totalArea.toString() << " scale=" << display.scale << std::endl;
            screens_.push_back(display.userArea);
        }
        require(!screens_.empty(), "no displays");
        if (output_ != File()) require(output_.createDirectory().wasOk(), "output directory");
        processor_.prepareToPlay(48000, 512);
        processor_.getSettings().getTheme() = THEME_DARK;
        editor_.reset(processor_.createEditorIfNeeded());
        require(editor_ != nullptr, "editor");
        device_ = findDevice(*editor_);
        require(device_ != nullptr, "device");
        window_.setContentNonOwned(editor_.get(), true);
        window_.centreAroundComponent(nullptr, editor_->getWidth(), editor_->getHeight());
        moveTo(0);
        window_.setVisible(true);
        startTimer(900);
    }

    ~DisplayTest() override
    {
        stopTimer();
        window_.clearContentComponent();
        processor_.editorBeingDeleted(editor_.get());
        editor_.reset();
        processor_.releaseResources();
    }

private:
    void moveTo(size_t index)
    {
        auto area = screens_[index];
        window_.setCentrePosition(area.getCentre());
        window_.repaint();
    }

    void save(const Image& image, const String& name)
    {
        if (output_ == File()) return;
        auto file = output_.getChildFile(name + ".png");
        FileOutputStream out(file);
        require(out.openedOk() && out.setPosition(0) && out.truncate().wasOk()
                && PNGImageFormat().writeImageToStream(image, out), "write capture");
    }

    void exercise(int index)
    {
        const auto* display = Desktop::getInstance().getDisplays().getDisplayForRect(window_.getBounds());
        require(display != nullptr, "window display");
        const auto expectedScreen = static_cast<size_t>(index == 1 && screens_.size() > 1 ? 1 : 0);
        require(screens_[expectedScreen].contains(window_.getBounds().getCentre()), "window move");
        std::cout << "window " << index << " display=" << display->totalArea.toString()
                  << " scale=" << display->scale << " componentScale=" << sm::dpiScale(*device_)
                  << " backingScale=" << window_.backingScale
                  << " device=" << device_->getBounds().toString() << std::endl;
        require(sm::dpiScale(*device_) == 1.0f && device_->getWidth() == layout::STANDARD_WIDTH,
                "desktop layout must stay in logical coordinates");
       #if JUCE_MAC
        require(std::abs(window_.backingScale - display->scale) < 0.01, "wrong window backing scale");
       #endif
        const auto initialWidth = editor_->getWidth();
        auto* panel = findSettings(*editor_);
        require(panel && !panel->isVisible(), "settings initially closed");
        panel->setVisible(true);
        require(editor_->getWidth() > initialWidth && panel->isShowing(), "settings column opens");
        device_->handleIncomingMidiMessage(MidiMessage::songPositionPointer(16383));
        save(editor_->createComponentSnapshot(editor_->getLocalBounds()), "settings-" + String(index));
        auto* scroll = panel->findParentComponentOfClass<Viewport>();
        require(scroll && scroll->getViewedComponent() == panel, "settings viewport");
        const auto initialHeight = editor_->getHeight();
        editor_->setSize(editor_->getWidth(), 220);
        scroll->setViewPosition(0, panel->getHeight());
        require(scroll->getViewPositionY() > 0, "short editor can scroll settings");
        scroll->setViewPosition(0, 0);
        editor_->setSize(editor_->getWidth(), initialHeight);
        panel->setVisible(false);
        require(editor_->getWidth() == initialWidth, "closing settings restores width");
        device_->resetChannelData();
        device_->handleIncomingMidiMessage(MidiMessage::midiStart());
        for (int i = 0; i < 12; ++i)
        {
            device_->handleIncomingMidiMessage(MidiMessage::controllerEvent(1, 74, (i * 11) % 128));
            device_->handleIncomingMidiMessage(MidiMessage::pitchWheel(1, 3000 + i * 800));
            Thread::sleep(55);
        }
        device_->setPaused(true);
        auto& settings = processor_.getSettings();
        settings.setVisualization(Visualization::visualizationBar);
        const float captureScale = display->scale;
        auto bar = device_->createComponentSnapshot(device_->getLocalBounds(), true, captureScale);
        require(bar.isValid() && bar.getWidth() == roundToInt(device_->getWidth() * captureScale),
                "snapshot must apply the display scale exactly once");
        uint64_t previousGraph = 0;
        for (int height : {1, 2, 3})
        {
            settings.setVisualization(Visualization::visualizationGraph);
            settings.setControlGraphHeight(height);
            auto graph = device_->createComponentSnapshot(device_->getLocalBounds(), true, captureScale);
            auto repeat = device_->createComponentSnapshot(device_->getLocalBounds(), true, captureScale);
            require(graph.isValid() && fingerprint(graph) == fingerprint(repeat), "unstable graph");
            const auto graphHash = fingerprint(graph);
            require(graphHash != fingerprint(bar) && graphHash != previousGraph, "graph mode or height");
            previousGraph = graphHash;
            if (index == 0 && height == 2)
                save(device_->createComponentSnapshot(device_->getLocalBounds(), true, 1.25f), "scale-1.25-graph-2");
            if (index < 2)
                save(graph, "display-" + String(index) + "-graph-" + String(height));
        }
        if (index < 2)
            save(bar, "display-" + String(index) + "-bar");
        auto hitPoint = window_.getLocalPoint(device_, Point<int>(1, 1));
        auto* hit = window_.getComponentAt(hitPoint);
        require(hit == device_, "visible device hit");
        const auto original = device_->getBounds();
        for (int width : {1, 12, 23, 24, 40, 75, 100, 150, 320})
        {
            device_->setSize(width, original.getHeight());
            auto image = device_->createComponentSnapshot(device_->getLocalBounds());
            require(image.isValid(), "narrow snapshot");
            require(device_->getLocalBounds().contains(0, 0)
                    && device_->getLocalBounds().contains(width - 1, 0)
                    && !device_->getLocalBounds().contains(width, 0), "device bounds");
        }
        device_->setBounds(original);
        device_->setPaused(false);
    }

    void timerCallback() override
    {
        exercise(step_);
        ++step_;
        if (step_ == 1 && screens_.size() > 1) moveTo(1);
        else if (step_ == 2 && screens_.size() > 1) moveTo(0);
        else
        {
            stopTimer();
            std::cout << "display regression passed, displays=" << screens_.size() << std::endl;
            MessageManager::getInstance()->stopDispatchLoop();
        }
    }

    File output_;
    std::vector<Rectangle<int>> screens_;
    ShowMIDIPluginAudioProcessor processor_;
    std::unique_ptr<AudioProcessorEditor> editor_;
    MidiDeviceComponent* device_ = nullptr;
    TestWindow window_;
    int step_ = 0;
};
}

int main(int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    checkHostClock();
    DisplayTest test(argc > 1 ? File::getCurrentWorkingDirectory().getChildFile(argv[1]) : File());
    MessageManager::getInstance()->runDispatchLoop();
}
