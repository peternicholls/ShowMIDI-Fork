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
#pragma once

// Keep this header usable by the standalone queue, history and layout tests.
#include <cstddef>
#include <cstdint>
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

// Build definitions can override the demo-data switch.
#ifndef SHOW_TEST_DATA
#define SHOW_TEST_DATA 0
#endif

namespace juce { class String; }

namespace showmidi
{
    struct Theme;

    // Persisted enum values and property keys must remain compatible with saved sessions.
    enum Visualization
    {
        visualizationBar = 1,
        visualizationGraph
    };

    enum NoteFormat
    {
        formatName = 1,
        formatNumber
    };

    enum NumberFormat
    {
        formatDecimal = 1,
        formatHexadecimal
    };

    enum WindowPosition
    {
        windowRegular = 1,
        windowAlwaysOnTop
    };

    namespace config
    {
        // Settings panel choices. Timeouts are in seconds and graph heights in rows.
        inline constexpr int octaveLow = 2, octaveMiddle = 3, octaveHigh = 4;
        inline constexpr int timeoutShort = 2, timeoutMedium = 5, timeoutLong = 10;
        inline constexpr int timeoutNever = 0;
        inline constexpr int graphCompact = 1, graphMedium = 2, graphLarge = 3;
        static_assert(octaveLow < octaveMiddle && octaveMiddle < octaveHigh);
        static_assert(timeoutNever < timeoutShort && timeoutShort < timeoutMedium && timeoutMedium < timeoutLong);
        static_assert(graphCompact > 0 && graphCompact < graphMedium && graphMedium < graphLarge);

        // Application and input behaviour.
        inline constexpr bool allowMultipleInstances = true;
        inline constexpr bool sidebarInitiallyExpanded = false;
        inline constexpr bool nativeTitleBar = true;
        inline constexpr bool resizable = true;
        inline constexpr bool resizeCorner = true;
        inline constexpr int minVisibleDevices = 1, maxVisibleDevices = 6;
        inline constexpr int renderHz = 30, devicePollHz = 5;
        inline constexpr int focusRetryMs = 100;
        static_assert(minVisibleDevices > 0 && minVisibleDevices <= maxVisibleDevices);
        static_assert(renderHz > 0 && renderHz <= 1000 && devicePollHz > 0 && devicePollHz <= 1000);
        static_assert(focusRetryMs > 0);
        inline constexpr int renderIntervalMs = 1000 / renderHz;
        inline constexpr char closeKey = 'w', visualizationKey = 'v';
        inline constexpr bool useSharps = true, showOctave = true;
        inline constexpr int fineTuneDecimals = 2;
        inline constexpr char website[] = "https://uwyn.com";
        inline constexpr char themeExtension[] = ".svg";
        inline constexpr char themeFileStem[] = "theme";
        inline constexpr char settingsSuffix[] = "settings";
        inline constexpr char macSettingsFolder[] = "Application Support";

        // Queue cursors wrap at 2^32. Each event must also hold a three-byte MIDI message.
        inline constexpr std::uint32_t queueCapacity = 4096;
        inline constexpr int sysexPreviewBytes = 20, sysexBytesPerRow = 5;
        inline constexpr int parserInitialBytes = 2048;
        static_assert(queueCapacity > 0 && (queueCapacity & (queueCapacity - 1)) == 0);
        static_assert(sysexPreviewBytes >= 2 && sysexBytesPerRow > 0 && parserInitialBytes > 0);

        inline constexpr int activityLitMs = 300, activityRefreshMs = 100;
        inline constexpr int idleTimeoutMultiplier = 2;

        constexpr bool activeColumn(std::int64_t last, std::int64_t now, int timeout)
        {
            return last != 0 && (timeout == timeoutNever || now - last <= timeout * idleTimeoutMultiplier * 1000);
        }

        // MIDI clock smoothing and display.
        inline constexpr std::size_t clockWindow = 48;
        inline constexpr std::size_t clockReadySamples = clockWindow * 3 / 4;
        inline constexpr double clockTolerance = 0.15;
        inline constexpr double minBpm = 20.0, maxBpm = 360.0;
        inline constexpr double bpmUpdateSeconds = 0.5;
        inline constexpr double clockGapSeconds = 2.0, clockJumpWindow = 1.5;
        inline constexpr double clockJumpBpm = 4.0, clockJumpFraction = 0.03;
        inline constexpr double clockCorrection = 0.35, clockCorrectionSeconds = 0.35;
        inline constexpr double clockHysteresis = 0.75, clockHoldSeconds = 0.6;
        static_assert(clockTolerance > 0 && bpmUpdateSeconds >= 0);
        static_assert(clockReadySamples >= 2 && clockReadySamples < clockWindow);
        static_assert(minBpm > 0 && minBpm < maxBpm);
    }

    // Graph columns and retained samples, including the predecessor at the left edge.
    inline constexpr int graphUnitMs = 50;
    inline constexpr std::size_t graphCapacity = 512;
    static_assert(graphUnitMs > 0 && graphCapacity >= 2);

    class Settings
    {
    public:
        static constexpr Visualization DEFAULT_VISUALIZATION { visualizationBar };
        static constexpr int DEFAULT_OCTAVE_MIDDLE_C { config::octaveMiddle };
        static constexpr NoteFormat DEFAULT_NOTE_FORMAT { formatName };
        static constexpr NumberFormat DEFAULT_NUMBER_FORMAT { formatDecimal };
        static constexpr int DEFAULT_TIMEOUT_DELAY { config::timeoutShort };
        static constexpr int DEFAULT_CONTROL_GRAPH_HEIGHT { config::graphCompact };
        static constexpr WindowPosition DEFAULT_WINDOW_POSITION { windowRegular };

        static constexpr bool DEFAULT_DEVICE_VISIBLE = true;

        // Storage keys shared by the standalone properties file and plug-in state.
        inline static constexpr char VISUALIZATION[] = "visualization";
        inline static constexpr char OCTAVE_MIDDLE_C[] = "octaveMiddleC";
        inline static constexpr char NOTE_FORMAT[] = "noteFormat";
        inline static constexpr char NUMBER_FORMAT[] = "numberFormat";
        inline static constexpr char TIMEOUT_DELAY[] = "timeoutDelay";
        inline static constexpr char WINDOW_POSITION[] = "windowPosition";
        inline static constexpr char CONTROL_GRAPH_HEIGHT[] = "controlGraphHeight";
        inline static constexpr char MIDI_DEVICE_PINNED_PREFIX[] = "midiDevice:pinned:";
        inline static constexpr char SIDEBAR_EXPANDED[] = "sidebarExpanded";
        inline static constexpr char AUTO_HIDE_INACTIVE_DEVICES[] = "autoHideInactiveDevices";
        inline static constexpr char MIDI_DEVICE_VISIBLE_PREFIX[] = "midiDevice:visible:";
        inline static constexpr char THEME[] = "theme";

        Settings() = default;
        virtual ~Settings() = default;

        virtual Visualization getVisualization() = 0;
        virtual void setVisualization(Visualization) = 0;

        virtual int getOctaveMiddleC() = 0;
        virtual void setOctaveMiddleC(int) = 0;

        virtual NoteFormat getNoteFormat() = 0;
        virtual void setNoteFormat(NoteFormat) = 0;

        virtual NumberFormat getNumberFormat() = 0;
        virtual void setNumberFormat(NumberFormat) = 0;

        virtual int getTimeoutDelay() = 0;
        virtual void setTimeoutDelay(int) = 0;

        virtual WindowPosition getWindowPosition() = 0;
        virtual void setWindowPosition(WindowPosition) = 0;

        virtual int getControlGraphHeight() = 0;
        virtual void setControlGraphHeight(int) = 0;

        virtual Theme& getTheme() = 0;
        virtual void storeTheme() = 0;

        virtual bool isMidiDeviceVisible(const juce::String&) = 0;
        virtual void setMidiDeviceVisible(const juce::String&, bool) = 0;

        virtual bool isMidiDevicePinned(const juce::String&) = 0;
        virtual void setMidiDevicePinned(const juce::String&, bool) = 0;

        virtual bool isSidebarExpanded() = 0;
        virtual void setSidebarExpanded(bool) = 0;

        virtual bool isAutoHideInactiveDevices() = 0;
        virtual void setAutoHideInactiveDevices(bool) = 0;

    };
}

// Logical dimensions before DPI scaling. Settings and About vertical positions use lines.
namespace showmidi::layout
{
    // macOS uses logical points on both Retina and standard displays. JUCE
    // scales the backing pixels for the window, including during screen moves.
#if defined(__APPLE__) && TARGET_OS_OSX
    inline constexpr bool macDesktop = true;
#else
    inline constexpr bool macDesktop = false;
#endif
    inline constexpr int COLUMN_GAP = 6;
    inline constexpr int MIN_EDITOR_HEIGHT = 180;
    inline constexpr int MIN_CONTROLLER_WIDTH = macDesktop ? 88 : 16;
    inline constexpr int EMPTY_MARGIN = 23, EMPTY_TOP = 24;
    inline constexpr int PARAM_LABEL_PERCENT = 40, PARAM_VALUE_GAP = 2;
    static_assert(PARAM_LABEL_PERCENT > 0 && PARAM_LABEL_PERCENT < 100);
    inline constexpr float SETTINGS_SECTION_LINES = 3;
    inline constexpr float SETTINGS_SHORT_LINES = 6 * SETTINGS_SECTION_LINES + 4.5f;
    inline constexpr float SETTINGS_FULL_LINES = SETTINGS_SHORT_LINES + SETTINGS_SECTION_LINES;
    inline constexpr float SETTINGS_TITLE_LINE = 1, SETTINGS_OPTIONS_LINE = 2;
    inline constexpr float SWATCH_GAP_LINES = 2, SWATCH_PITCH_LINES = 1.5f;
    inline constexpr float SWATCH_STROKE = 1;
    inline constexpr float ABOUT_TITLE_LINE = 1, ABOUT_VERSION_LINE = 2, ABOUT_LINK_LINE = 4;
    inline constexpr float ABOUT_BOTTOM_LINES = 1, ABOUT_HEIGHT_LINES = 8;

    // MAIN LAYOUT DIMENSIONS
    inline constexpr int STANDARD_WIDTH = macDesktop ? 252 : 150;
    inline constexpr int WIDTH_SEPARATOR = 48;
    inline constexpr int X_MID = 171;
    inline constexpr int DEFAULT_WINDOW_HEIGHT = 600;
    inline constexpr int DEFAULT_EDITOR_HEIGHT = 600;

    // TYPOGRAPHY
    inline constexpr int FONT_SIZE = macDesktop ? 15 : 9;
    inline constexpr int LINE_HEIGHT_NARROW = 16;
    inline constexpr int LINE_HEIGHT_NORMAL = 22;

    // SIDEBAR LAYOUT
    inline constexpr int SIDEBAR_EXPANDED_WIDTH = 210;
    inline constexpr int SIDEBAR_EXPANDED_WIDTH_NARROW = 122;
    inline constexpr int SIDEBAR_COLLAPSED_WIDTH = 36;

    // Sidebar button positions - collapsed state
    inline constexpr int SIDEBAR_X_COLLAPSED = 14;
    inline constexpr int SIDEBAR_Y_COLLAPSED = 13;

    // Sidebar button positions - expanded state
    inline constexpr int SIDEBAR_X_EXPANDED = 12;
    inline constexpr int SIDEBAR_Y_EXPANDED = 13;

    // Settings button position
    inline constexpr int SIDEBAR_X_SETTINGS = 12;
    inline constexpr int SIDEBAR_Y_SETTINGS_COLLAPSED = 112;
    inline constexpr int SIDEBAR_Y_ACTIVITY = 150;
    inline constexpr int ACTIVITY_DOT_SIZE = 6;
    inline constexpr int SIDEBAR_Y_SETTINGS = 11;

    // Play button positions
    inline constexpr int SIDEBAR_X_PLAY_COLLAPSED = 12;
    inline constexpr int SIDEBAR_Y_PLAY_COLLAPSED = 44;
    inline constexpr int SIDEBAR_X_PLAY_EXPANDED = 40;
    inline constexpr int SIDEBAR_Y_PLAY_EXPANDED = 11;

    // Visualization button positions
    inline constexpr int SIDEBAR_X_VISUALIZATION_COLLAPSED = 12;
    inline constexpr int SIDEBAR_Y_VISUALIZATION_COLLAPSED = 78;
    inline constexpr int SIDEBAR_X_VISUALIZATION_EXPANDED = 68;
    inline constexpr int SIDEBAR_Y_VISUALIZATION_EXPANDED = 11;

    // Reset button positions
    inline constexpr int SIDEBAR_X_RESET_COLLAPSED = 12;
    inline constexpr int SIDEBAR_Y_RESET_COLLAPSED = 46;
    inline constexpr int SIDEBAR_X_RESET_EXPANDED = 39;
    inline constexpr int SIDEBAR_Y_RESET_EXPANDED = 11;

    // Help button position
    inline constexpr int SIDEBAR_X_HELP = 12;
    inline constexpr int SIDEBAR_Y_HELP = 12;

    // PORT LAYOUT IN SIDEBAR
    inline constexpr int SIDEBAR_X_PORTLIST = 12;
    inline constexpr int SIDEBAR_Y_PORTLIST = macDesktop ? 38 : 24;
    inline constexpr int PORTLIST_Y_VISIBILITY = -2;
    inline constexpr int PORTLIST_X_VISIBILITY = 10;
    inline constexpr int PORTLIST_PORT_Y_SPACING = macDesktop ? 24 : 14;
    inline constexpr int PORTLIST_X_PORT = 34;
    inline constexpr int PORTLIST_PORT_RIGHT_MARGIN = 8;
    inline constexpr int SIDEBAR_PORTLIST_BOTTOM_MARGIN = 36;

    // BUTTON LAYOUT
    inline constexpr int BUTTON_DEFAULT_TOUCH_OUTSET = macDesktop ? 5 : 12;

    // SCROLLBAR LAYOUT
    inline constexpr int SCROLLBAR_THICKNESS = 8;

    // MIDI DEVICE LAYOUT
    inline constexpr int MIDI_DEVICE_SPACING = 2;

    // POPUP WINDOWS
    inline constexpr int POPUP_COLOR_SELECTOR_WIDTH = 300;
    inline constexpr int POPUP_COLOR_SELECTOR_HEIGHT = 400;

    // SETTINGS COMPONENT LAYOUT
    inline constexpr int SETTINGS_LEFT_MARGIN = 14;
    inline constexpr int SETTINGS_BUTTON_GAP = 16;
    inline constexpr int SETTINGS_BUTTON_GAP_4COL = 13;
    inline constexpr int SETTINGS_CLOSE_BUTTON_RIGHT = macDesktop ? 10 : 12;
    inline constexpr int SETTINGS_CLOSE_BUTTON_TOP = macDesktop ? 10 : 3;

    // SEPARATOR ELEMENTS
    inline constexpr int X_SEPARATOR = 1;
    inline constexpr int Y_SEPARATOR = 2;
    inline constexpr int HEIGHT_SEPARATOR = 1;
    inline constexpr int HEIGHT_INDICATOR = 1;

    // MIDI DEVICE COMPONENT LAYOUT
    inline constexpr int X_PORT = 24;
    inline constexpr int Y_PORT = 12;

    // CLOCK DISPLAY
    inline constexpr int X_CLOCK = 23;
    inline constexpr int Y_CLOCK = 12;
    inline constexpr int X_CLOCK_BPM = 24;
    inline constexpr int Y_CLOCK_PADDING = 8;

    // SYSEX DISPLAY
    inline constexpr int X_SYSEX = 23;
    inline constexpr int Y_SYSEX = 12;
    inline constexpr int X_SYSEX_LENGTH = 24;
    inline constexpr int Y_SYSEX_PADDING = 8;
    inline constexpr int X_SYSEX_DATA = 75;
    inline constexpr int X_SYSEX_DATA_WIDTH = 31;

    // CHANNEL DISPLAY
    inline constexpr int X_CHANNEL = 23;
    inline constexpr int X_CHANNEL_MPE = 84;
    inline constexpr int X_CHANNEL_MPE_TYPE = macDesktop ? 120 : 110;
    inline constexpr int Y_CHANNEL = 12;
    inline constexpr int Y_CHANNEL_MARGIN = 8;
    inline constexpr int Y_CHANNEL_PADDING = 8;

    // PROGRAM CHANGE DISPLAY
    inline constexpr int X_PRGM = 24;

    // PITCH BEND DISPLAY
    inline constexpr int X_PB = 84;
    inline constexpr int Y_PB = 7;
    inline constexpr int X_PB_DATA = 24;

    // PARAMETER DISPLAY
    inline constexpr int X_PARAM = 84;
    inline constexpr int Y_PARAM = 7;
    inline constexpr int X_PARAM_DATA = 24;

    // NOTE DISPLAY
    inline constexpr int X_NOTE = macDesktop ? 36 : 48;
    inline constexpr int Y_NOTE = 7;
    inline constexpr int X_ON_OFF = 84;
    inline constexpr int X_NOTE_DATA = X_MID - COLUMN_GAP;

    // POLYPHONIC PRESSURE DISPLAY
    inline constexpr int X_PP = 84;
    inline constexpr int Y_PP = 7;
    inline constexpr int X_PP_DATA = X_MID - COLUMN_GAP;

    // CONTROL CHANGE DISPLAY
    inline constexpr int X_CC = X_MID + COLUMN_GAP;
    inline constexpr int Y_CC = 7;
    inline constexpr int X_CC_DATA = 24;
} // namespace showmidi::layout

// ARGB colours. The theme fields follow the order of Theme's colour members.
namespace showmidi::palette
{
    inline constexpr float optionAlpha = 0.7f;
    inline constexpr double minContrast = 0.3;
    static_assert(minContrast >= 0 && minContrast < 0.5);
    inline constexpr std::uint32_t outline = 0x00000000, button = 0xff2e2e2e;
    inline constexpr std::uint32_t scrollThumb = 0xff999999, scrollTrack = 0xff666666;
    inline constexpr std::uint32_t window = 0xff1e1e1e, widget = 0xff323232;
    inline constexpr std::uint32_t border = 0xff989898, text = 0xffffffff;
    inline constexpr std::uint32_t fill = 0xffa2a2a2, highlight = 0xff4f4f4f;

    namespace dark
    {
        inline constexpr std::uint32_t colorBackground = 0xFF29272B;
        inline constexpr std::uint32_t colorSidebar = 0xFF201E21;
        inline constexpr std::uint32_t colorSeparator = 0xFF66606B;
        inline constexpr std::uint32_t colorTrack = 0xFF201E21;
        inline constexpr std::uint32_t colorLabel = 0xFF66606B;
        inline constexpr std::uint32_t colorData = 0xFFFFFFFF;
        inline constexpr std::uint32_t colorPositive = 0xFF66ADF3;
        inline constexpr std::uint32_t colorNegative = 0xFFD8414E;
        inline constexpr std::uint32_t colorController = 0xFFFFAB2B;
    }

    namespace light
    {
        inline constexpr std::uint32_t colorBackground = 0xFFF2F2F2;
        inline constexpr std::uint32_t colorSidebar = 0xFFFFFFFF;
        inline constexpr std::uint32_t colorSeparator = 0xFFA0A0A0;
        inline constexpr std::uint32_t colorTrack = 0xFFFFFFFF;
        inline constexpr std::uint32_t colorLabel = 0xFFA0A0A0;
        inline constexpr std::uint32_t colorData = 0xFF222222;
        inline constexpr std::uint32_t colorPositive = 0xFF66ADF3;
        inline constexpr std::uint32_t colorNegative = 0xFFD8414E;
        inline constexpr std::uint32_t colorController = 0xFFFFAB2B;
    }
}
