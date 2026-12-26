// SPDX-License-Identifier: GPL-3.0-or-later
#include "PluginEditor.h"
#include "SettingsManager.h"
#include <atomic>
#include <iostream>
#include <thread>

using namespace showmidi;

static void check(bool ok, const char* message)
{
    if (!ok)
    {
        std::cerr << message << std::endl;
        std::exit(1);
    }
}

struct PreviewProbe : SettingsManager
{
    explicit PreviewProbe(PluginSettings& settings) : settings_(settings) {}
    bool isPlugin() override { return true; }
    Component* getTopLevelComponent() override { return nullptr; }
    Settings& getSettings() override { return settings_; }
    void applySettings() override { ++applied; }
    void storeSettings() override { ++stored; }
    MidiDevicesListeners& getMidiDevicesListeners() override { return listeners_; }
    PluginSettings& settings_;
    MidiDevicesListeners listeners_;
    int applied = 0, stored = 0;
};

static bool completed = false;

struct ThemeRun : Timer, ChangeListener
{
    ShowMIDIPluginAudioProcessor processor;
    PreviewProbe preview { processor.getSettings() };
    std::unique_ptr<ShowMIDIPluginAudioProcessorEditor> first, second;
    MemoryBlock saved;
    String original;
    int phase = 0, notifications = 0;
    Rectangle<int> firstBounds, secondBounds;

    ThemeRun()
    {
        auto& theme = processor.getSettings().getTheme();
        theme = THEME_DARK;
        original = theme.generateXml();
        processor.getStateInformation(saved);
        first = std::make_unique<ShowMIDIPluginAudioProcessorEditor>(&processor);
        second = std::make_unique<ShowMIDIPluginAudioProcessorEditor>(&processor);
        processor.addChangeListener(this);
        firstBounds = first->getBounds();
        secondBounds = second->getBounds();
        const auto valid = File::createTempFile(".svg");
        const auto invalid = File::createTempFile(".svg");
        check(valid.replaceWithText("<svg><g id='label' fill='#ffee00'/></svg>")
              && invalid.replaceWithText("<svg><g id='track' fill='#bad'/></svg>"), "fixture files");
        preview.importThemeFiles(StringArray { valid.getFullPathName(), invalid.getFullPathName() });
        check(theme.generateXml() == original && preview.stored == 0, "multi-file rollback");
        preview.importThemeFiles({});
        check(theme.generateXml() == original && preview.stored == 0, "cancelled import");
        preview.importThemeFiles(StringArray { valid.getFullPathName() });
        preview.importThemeFiles(StringArray { valid.getFullPathName() });
        check(preview.stored == 2 && theme.colorLabel == Colour(0xffffee00), "repeated import");
        check(theme.parseXml(original), "restore fixture");
        preview.stored = 0;
        valid.deleteFile();
        invalid.deleteFile();
        check(!theme.parseXml("<svg><g id='label' fill='#ffee00'/><g id='track' fill='#bad'/></svg>")
              && theme.generateXml() == original, "malformed import rollback");
        for (int i = 0; i < 20; ++i) preview.invalidateTheme(false);
        startTimer(100);
    }

    void changeListenerCallback(ChangeBroadcaster*) override { ++notifications; }

    static Colour background(Component& component)
    {
        auto image = component.createComponentSnapshot(component.getLocalBounds());
        return image.getPixelAt(0, 0);
    }

    void timerCallback() override
    {
        auto& theme = processor.getSettings().getTheme();
        if (phase++ == 0)
        {
            check(preview.applied == 1, "preview coalescing");
            preview.commitThemePreview();
            check(preview.stored == 1, "preview commit");
            theme = THEME_LIGHT;
            processor.notifySettingsChanged();
            check(background(*first) == THEME_LIGHT.colorSidebar
                  && background(*second) == THEME_LIGHT.colorSidebar, "two view colours");
            check(first->getBounds() == firstBounds && second->getBounds() == secondBounds,
                  "colour change altered geometry");
            // A host can restore on a worker thread while editors are open.
            std::thread host([this] { processor.setStateInformation(saved.getData(), static_cast<int>(saved.getSize())); });
            host.join();
            MemoryBlock pending;
            std::thread read([&] { processor.getStateInformation(pending); });
            read.join();
            check(pending == saved, "pending state readback");
        }
        else if (phase == 2)
        {
            check(theme.generateXml() == original, "background restore");
            check(notifications > 0, "editor notification");
            check(background(*first) == THEME_DARK.colorSidebar
                  && background(*second) == THEME_DARK.colorSidebar, "restored view colours");
            // Close one view while a notification is pending.
            theme = THEME_LIGHT;
            processor.notifySettingsChanged();
            second.reset();
        }
        else
        {
            check(background(*first) == THEME_LIGHT.colorSidebar, "remaining view colour");
            MemoryBlock lightState;
            processor.getStateInformation(lightState);
            processor.removeChangeListener(this);
            first.reset();
            ShowMIDIPluginAudioProcessor reopened;
            reopened.setStateInformation(lightState.getData(), static_cast<int>(lightState.getSize()));
            ShowMIDIPluginAudioProcessorEditor restored(&reopened);
            check(background(restored) == THEME_LIGHT.colorSidebar, "reopened theme");
            stopTimer();
            completed = true;
            std::cout << "Theme regression passed, notifications=" << notifications << std::endl;
            MessageManager::getInstance()->stopDispatchLoop();
        }
    }
};

struct ThemeApplication : JUCEApplication
{
    const String getApplicationName() override { return "ShowMIDI theme regression"; }
    const String getApplicationVersion() override { return "1"; }
    void initialise(const String& args) override
    {
        const auto scale = args.getFloatValue();
        if (scale > 0.0f) Desktop::getInstance().setGlobalScaleFactor(scale);
        run = std::make_unique<ThemeRun>();
    }
    void shutdown() override { run.reset(); }
    void anotherInstanceStarted(const String&) override {}
    void systemRequestedQuit() override { MessageManager::getInstance()->stopDispatchLoop(); }
    std::unique_ptr<ThemeRun> run;
};

int main(int argc, char* argv[])
{
    JUCEApplicationBase::createInstance = []() -> JUCEApplicationBase* { return new ThemeApplication(); };
    const int result = JUCEApplicationBase::main(argc, const_cast<const char**>(argv));
    return completed ? result : 1;
}
