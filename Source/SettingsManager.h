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
#pragma once

#include <JuceHeader.h>

#include "MidiDevicesListener.h"
#include "Settings.h"
#include "Theme.h"

namespace showmidi
{
    class SettingsManager : private juce::AsyncUpdater
    {
    public:
        virtual ~SettingsManager() { cancelPendingUpdate(); }

        // Theme fields are colours only. Persist committed changes immediately
        // and coalesce live colour-picker previews on the message thread.
        void invalidateTheme(bool persist = true)
        {
            jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
            if (!persist)
            {
                previewDirty_ = true;
                triggerAsyncUpdate();
                return;
            }
            cancelPendingUpdate();
            previewDirty_ = false;
            storeSettings(); // Both managers already repaint their root view.
        }

        void commitThemePreview()
        {
            if (previewDirty_) invalidateTheme();
        }

        void importThemeFiles(const StringArray& files)
        {
            auto& theme = getSettings().getTheme();
            auto candidate = theme;
            bool imported = false;
            for (const auto& path : files)
            {
                if (!path.endsWithIgnoreCase(config::themeExtension)) continue;
                if (!candidate.parseXml(File(path).loadFileAsString())) return;
                imported = true;
            }
            if (!imported) return;
            theme = candidate;
            invalidateTheme();
        }
        
        virtual bool isPlugin() = 0;
        virtual Component* getTopLevelComponent() = 0;
        
        virtual Settings& getSettings() = 0;
        virtual void applySettings() = 0;
        virtual void storeSettings() = 0;
        
        virtual MidiDevicesListeners& getMidiDevicesListeners() = 0;
    private:
        bool previewDirty_ { false };
        void handleAsyncUpdate() override { applySettings(); }
    };
}
