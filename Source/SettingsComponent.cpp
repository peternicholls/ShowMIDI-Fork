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
#include "SettingsComponent.h"

#include "MidiDeviceComponent.h"
#include "PaintedButton.h"
#include "PopupColourSelector.h"
#include "ShowMidiApplication.h"
#include "SidebarComponent.h"
#include "LayoutConstants.h"
#include "DpiScaling.h"

namespace showmidi
{
struct SettingsComponent::Pimpl : public Button::Listener, public Value::Listener
{
    Pimpl(SettingsComponent* owner, SettingsManager* manager) : owner_(owner), manager_(manager)
    {
        octaveLowButton_ = std::make_unique<PaintedButton>(String("oct ") + String(config::octaveLow));
        octaveMiddleButton_ = std::make_unique<PaintedButton>(String("oct ") + String(config::octaveMiddle));
        octaveHighButton_ = std::make_unique<PaintedButton>(String("oct ") + String(config::octaveHigh));
        notesNameButton_ = std::make_unique<PaintedButton>("name");
        notesNumberButton_ = std::make_unique<PaintedButton>("number");
        numbersDecButton_ = std::make_unique<PaintedButton>("decimal");
        numbersHexButton_ = std::make_unique<PaintedButton>("hexadecimal");
        timeoutShortButton_ = std::make_unique<PaintedButton>(String(config::timeoutShort) + "sec");
        timeoutMediumButton_ = std::make_unique<PaintedButton>(String(config::timeoutMedium) + "sec");
        timeoutLongButton_ = std::make_unique<PaintedButton>(String(config::timeoutLong) + "sec");
        timeoutNeverButton_ = std::make_unique<PaintedButton>("never");
        keepButton_ = std::make_unique<PaintedButton>("keep");
        keepButton_->addListener(this);
        if (!manager_->isPlugin()) owner_->addAndMakeVisible(keepButton_.get());
        autoHideButton_ = std::make_unique<PaintedButton>("auto-hide");
        autoHideButton_->addListener(this);
        if (!manager_->isPlugin()) owner_->addAndMakeVisible(autoHideButton_.get());
        windowRegularButton_ = std::make_unique<PaintedButton>("regular");
        windowAlwaysOnTopButton_ = std::make_unique<PaintedButton>("always on top");
        graphCompactButton_ = std::make_unique<PaintedButton>("compact");
        graphMediumButton_ = std::make_unique<PaintedButton>("medium");
        graphLargeButton_ = std::make_unique<PaintedButton>("large");
        loadThemeButton_ = std::make_unique<PaintedButton>("load");
        saveThemeButton_ = std::make_unique<PaintedButton>("save");
        randomThemeButton_ = std::make_unique<PaintedButton>("random");
        resetThemeButton_ = std::make_unique<PaintedButton>("reset");
        colorBackgroundButton_ = std::make_unique<PaintedButton>();
        colorSidebarButton_ = std::make_unique<PaintedButton>();
        colorSeparatorButton_ = std::make_unique<PaintedButton>();
        colorTrackButton_ = std::make_unique<PaintedButton>();
        colorLabelButton_ = std::make_unique<PaintedButton>();
        colorDataButton_ = std::make_unique<PaintedButton>();
        colorPositiveButton_ = std::make_unique<PaintedButton>();
        colorNegativeButton_ = std::make_unique<PaintedButton>();
        colorControllerButton_ = std::make_unique<PaintedButton>();
        closeButton_ = std::make_unique<PaintedButton>();
        
        octaveLowButton_->addListener(this);
        octaveMiddleButton_->addListener(this);
        octaveHighButton_->addListener(this);
        notesNameButton_->addListener(this);
        notesNumberButton_->addListener(this);
        numbersDecButton_->addListener(this);
        numbersHexButton_->addListener(this);
        timeoutShortButton_->addListener(this);
        timeoutMediumButton_->addListener(this);
        timeoutLongButton_->addListener(this);
        timeoutNeverButton_->addListener(this);
        windowRegularButton_->addListener(this);
        windowAlwaysOnTopButton_->addListener(this);
        graphCompactButton_->addListener(this);
        graphMediumButton_->addListener(this);
        graphLargeButton_->addListener(this);
        loadThemeButton_->addListener(this);
        saveThemeButton_->addListener(this);
        randomThemeButton_->addListener(this);
        resetThemeButton_->addListener(this);
        colorBackgroundButton_->addListener(this);
        colorSidebarButton_->addListener(this);
        colorSeparatorButton_->addListener(this);
        colorTrackButton_->addListener(this);
        colorLabelButton_->addListener(this);
        colorDataButton_->addListener(this);
        colorPositiveButton_->addListener(this);
        colorNegativeButton_->addListener(this);
        colorControllerButton_->addListener(this);
        closeButton_->addListener(this);
        
        colorValueBackground_.addListener(this);
        colorValueSidebar_.addListener(this);
        colorValueSeparator_.addListener(this);
        colorValueTrack_.addListener(this);
        colorValueLabel_.addListener(this);
        colorValueData_.addListener(this);
        colorValuePositive_.addListener(this);
        colorValueNegative_.addListener(this);
        colorValueController_.addListener(this);
        
        owner_->addAndMakeVisible(octaveLowButton_.get());
        owner_->addAndMakeVisible(octaveMiddleButton_.get());
        owner_->addAndMakeVisible(octaveHighButton_.get());
        owner_->addAndMakeVisible(notesNameButton_.get());
        owner_->addAndMakeVisible(notesNumberButton_.get());
        owner_->addAndMakeVisible(numbersDecButton_.get());
        owner_->addAndMakeVisible(numbersHexButton_.get());
        owner_->addAndMakeVisible(timeoutShortButton_.get());
        owner_->addAndMakeVisible(timeoutMediumButton_.get());
        owner_->addAndMakeVisible(timeoutLongButton_.get());
        owner_->addAndMakeVisible(timeoutNeverButton_.get());
        if (!manager_->isPlugin() && SystemStats::getOperatingSystemType() != SystemStats::iOS)
        {
            owner_->addAndMakeVisible(windowRegularButton_.get());
            owner_->addAndMakeVisible(windowAlwaysOnTopButton_.get());
        }
        owner_->addAndMakeVisible(graphCompactButton_.get());
        owner_->addAndMakeVisible(graphMediumButton_.get());
        owner_->addAndMakeVisible(graphLargeButton_.get());
        owner_->addAndMakeVisible(loadThemeButton_.get());
        owner_->addAndMakeVisible(saveThemeButton_.get());
        owner_->addAndMakeVisible(randomThemeButton_.get());
        owner_->addAndMakeVisible(resetThemeButton_.get());
        owner_->addAndMakeVisible(colorBackgroundButton_.get());
        owner_->addAndMakeVisible(colorSidebarButton_.get());
        owner_->addAndMakeVisible(colorSeparatorButton_.get());
        owner_->addAndMakeVisible(colorTrackButton_.get());
        owner_->addAndMakeVisible(colorLabelButton_.get());
        owner_->addAndMakeVisible(colorDataButton_.get());
        owner_->addAndMakeVisible(colorPositiveButton_.get());
        owner_->addAndMakeVisible(colorNegativeButton_.get());
        owner_->addAndMakeVisible(colorControllerButton_.get());
        owner_->addAndMakeVisible(closeButton_.get());
        
        loadThemeChooser_ = std::make_unique<FileChooser>("Please choose which theme to load...", File::getSpecialLocation(File::userHomeDirectory), String("*") + config::themeExtension, true, false, manager_->getTopLevelComponent());
    }
    
    int getWidth()
    {
        return owner_->getWidth();
    }
    
    int getHeight()
    {
        return owner_->getHeight();
    }
    
    void repaint()
    {
        owner_->repaint();
    }
    
    void setSettingOptionFont(Graphics& g, std::function<bool()> condition)
    {
        g.setFont(manager_->getSettings().getTheme().fontData().withStyle(condition() ? Font::underlined : Font::plain));
    }
    
    /**
     * Calculate button width based on text width with padding.
     * Returns the width needed for setBoundsForTouch (includes touch outset expansion).
     */
    int calculateButtonWidth(const String& text)
    {
        auto& theme = manager_->getSettings().getTheme();
        auto font = theme.fontLabel();
#if JUCE_MAJOR_VERSION >= 8
        auto textWidth = GlyphArrangement::getStringWidthInt(font, text);
#else
        auto textWidth = font.getStringWidth(text);
#endif
        
        // Button width = text width (touch outset is added by setBoundsForTouch)
        return textWidth;
    }
    
    void updateDimensions()
    {
        auto& theme = manager_->getSettings().getTheme();
        
        int height;
        if (manager_->isPlugin() || SystemStats::getOperatingSystemType() == SystemStats::iOS)
        {
            height = sm::scaled(theme.linePosition(layout::SETTINGS_SHORT_LINES), *owner_);
        }
        else
        {
            height = sm::scaled(theme.linePosition(layout::SETTINGS_FULL_LINES), *owner_);
        }
        
        if (!manager_->isPlugin())
            height += sm::scaled(theme.linePosition(layout::SETTINGS_SECTION_LINES), *owner_);
        owner_->setSize(sm::getStandardWidth(*owner_) - sm::scaled(SidebarComponent::X_SETTINGS, *owner_) * 2, height);
    }

    void resized()
    {
        auto& settings = manager_->getSettings();
        auto& theme = settings.getTheme();
        
        auto left_margin = sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN);
        auto button_gap = sm::scaled(sm::layout::SETTINGS_BUTTON_GAP);
        auto button_gap4 = sm::scaled(sm::layout::SETTINGS_BUTTON_GAP_4COL);
        auto y_offset = theme.linePosition(layout::SETTINGS_OPTIONS_LINE);
        auto labelHeight = theme.labelHeight();
        
        // middle c
        
        auto octaveLowWidth = calculateButtonWidth(octaveLowButton_->getName());
        auto octaveMiddleWidth = calculateButtonWidth(octaveMiddleButton_->getName());
        auto octaveHighWidth = calculateButtonWidth(octaveHighButton_->getName());
        
        int x = left_margin;
        octaveLowButton_->setBoundsForTouch(x, y_offset, octaveLowWidth, labelHeight);
        x += octaveLowWidth + button_gap;
        octaveMiddleButton_->setBoundsForTouch(x, y_offset, octaveMiddleWidth, labelHeight);
        x += octaveMiddleWidth + button_gap;
        octaveHighButton_->setBoundsForTouch(x, y_offset, octaveHighWidth, labelHeight);
        
        // note format
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        auto notesNameWidth = calculateButtonWidth(notesNameButton_->getName());
        auto notesNumberWidth = calculateButtonWidth(notesNumberButton_->getName());
        
        x = left_margin;
        notesNameButton_->setBoundsForTouch(x, y_offset, notesNameWidth, labelHeight);
        x += notesNameWidth + button_gap;
        notesNumberButton_->setBoundsForTouch(x, y_offset, notesNumberWidth, labelHeight);
        
        // number format
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        auto numbersDecWidth = calculateButtonWidth(numbersDecButton_->getName());
        auto numbersHexWidth = calculateButtonWidth(numbersHexButton_->getName());
        
        x = left_margin;
        numbersDecButton_->setBoundsForTouch(x, y_offset, numbersDecWidth, labelHeight);
        x += numbersDecWidth + button_gap;
        numbersHexButton_->setBoundsForTouch(x, y_offset, numbersHexWidth, labelHeight);

        // timeout delay  NB: uses 4-column gap!

        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        auto timeoutShortWidth = calculateButtonWidth(timeoutShortButton_->getName());
        auto timeoutMediumWidth = calculateButtonWidth(timeoutMediumButton_->getName());
        auto timeoutLongWidth = calculateButtonWidth(timeoutLongButton_->getName());
        auto timeoutNeverWidth = calculateButtonWidth(timeoutNeverButton_->getName());
        
        x = left_margin;
        timeoutShortButton_->setBoundsForTouch(x, y_offset, timeoutShortWidth, labelHeight);
        x += timeoutShortWidth + button_gap4;
        timeoutMediumButton_->setBoundsForTouch(x, y_offset, timeoutMediumWidth, labelHeight);
        x += timeoutMediumWidth + button_gap4;
        timeoutLongButton_->setBoundsForTouch(x, y_offset, timeoutLongWidth, labelHeight);
        x += timeoutLongWidth + button_gap4;
        timeoutNeverButton_->setBoundsForTouch(x, y_offset, timeoutNeverWidth, labelHeight);
        
        if (!manager_->isPlugin() && SystemStats::getOperatingSystemType() != SystemStats::iOS)
        {
            // window position
            
            y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
            
            auto windowRegularWidth = calculateButtonWidth(windowRegularButton_->getName());
            auto windowAlwaysOnTopWidth = calculateButtonWidth(windowAlwaysOnTopButton_->getName());
            
            x = left_margin;
            windowRegularButton_->setBoundsForTouch(x, y_offset, windowRegularWidth, labelHeight);
            x += windowRegularWidth + button_gap;
            windowAlwaysOnTopButton_->setBoundsForTouch(x, y_offset, windowAlwaysOnTopWidth, labelHeight);
        }
        
        if (!manager_->isPlugin())
        {
            y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
            const auto keepWidth = calculateButtonWidth(keepButton_->getName());
            keepButton_->setBoundsForTouch(left_margin, y_offset, keepWidth, labelHeight);
            autoHideButton_->setBoundsForTouch(left_margin + keepWidth + button_gap, y_offset,
                                               calculateButtonWidth(autoHideButton_->getName()), labelHeight);
        }

        // control graph height
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        auto graphCompactWidth = calculateButtonWidth(graphCompactButton_->getName());
        auto graphMediumWidth = calculateButtonWidth(graphMediumButton_->getName());
        auto graphLargeWidth = calculateButtonWidth(graphLargeButton_->getName());
        
        x = left_margin;
        graphCompactButton_->setBoundsForTouch(x, y_offset, graphCompactWidth, labelHeight);
        x += graphCompactWidth + button_gap;
        graphMediumButton_->setBoundsForTouch(x, y_offset, graphMediumWidth, labelHeight);
        x += graphMediumWidth + button_gap;
        graphLargeButton_->setBoundsForTouch(x, y_offset, graphLargeWidth, labelHeight);
        
        // active theme NB: uses 4-column gap!
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        auto loadThemeWidth = calculateButtonWidth(loadThemeButton_->getName());
        auto saveThemeWidth = calculateButtonWidth(saveThemeButton_->getName());
        auto randomThemeWidth = calculateButtonWidth(randomThemeButton_->getName());
        auto resetThemeWidth = calculateButtonWidth(resetThemeButton_->getName());
        
        x = left_margin;
        loadThemeButton_->setBoundsForTouch(x, y_offset, loadThemeWidth, labelHeight);
        x += loadThemeWidth + button_gap4;
        saveThemeButton_->setBoundsForTouch(x, y_offset, saveThemeWidth, labelHeight);
        x += saveThemeWidth + button_gap4;
        randomThemeButton_->setBoundsForTouch(x, y_offset, randomThemeWidth, labelHeight);
        x += randomThemeWidth + button_gap4;
        resetThemeButton_->setBoundsForTouch(x, y_offset, resetThemeWidth, labelHeight);
        
        // theme colours
        
        y_offset += theme.linePosition(layout::SWATCH_GAP_LINES);
        
        int color_x = sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN);
        int color_x_offset = theme.linePosition(layout::SWATCH_PITCH_LINES);
        int color_y = y_offset;
        int color_y_offset = theme.linePosition(layout::SWATCH_PITCH_LINES);
        int color_w = theme.lineHeight();
        int color_h = theme.lineHeight();
        
        colorBackgroundButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorSidebarButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorSeparatorButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorTrackButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorLabelButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x = sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN);
        color_y += color_y_offset;
        colorDataButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorPositiveButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorNegativeButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        color_x += color_x_offset;
        colorControllerButton_->setBoundsForTouch(color_x, color_y, color_w, color_h);
        
        // close button
        
        closeButton_->setBoundsForTouch(getWidth() - sm::scaled(layout::SETTINGS_CLOSE_BUTTON_RIGHT) - closeSvg_->getWidth(),
                                        sm::scaled(layout::SETTINGS_CLOSE_BUTTON_TOP),
                                        closeSvg_->getWidth(), closeSvg_->getHeight());
        
    }
    void paint(Graphics& g)
    {
        auto& settings = manager_->getSettings();
        auto& theme = settings.getTheme();
        
        g.fillAll(theme.colorBackground);
        
        g.setColour(theme.colorData);
        g.drawRect(Rectangle<int>{0, 0, getWidth(), getHeight()});

        auto y_offset = theme.linePosition(layout::SETTINGS_TITLE_LINE);
        
        // middle c
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Middle C",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        setSettingOptionFont(g, [&settings] () { return settings.getOctaveMiddleC() == config::octaveLow; });
        octaveLowButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getOctaveMiddleC() == config::octaveMiddle; });
        octaveMiddleButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getOctaveMiddleC() == config::octaveHigh; });
        octaveHighButton_->drawName(g, Justification::centredLeft);
        
        // note format
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Note Format",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        setSettingOptionFont(g, [&settings] () { return settings.getNoteFormat() == NoteFormat::formatName; });
        notesNameButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getNoteFormat() == NoteFormat::formatNumber; });
        notesNumberButton_->drawName(g, Justification::centredLeft);
        
        // number format
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Number Format",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        setSettingOptionFont(g, [&settings] () { return settings.getNumberFormat() == NumberFormat::formatDecimal; });
        numbersDecButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getNumberFormat() == NumberFormat::formatHexadecimal; });
        numbersHexButton_->drawName(g, Justification::centredLeft);
        
        // timeout delay
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Timeout Delay",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        setSettingOptionFont(g, [&settings] () { return settings.getTimeoutDelay() == config::timeoutShort; });
        timeoutShortButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getTimeoutDelay() == config::timeoutMedium; });
        timeoutMediumButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getTimeoutDelay() == config::timeoutLong; });
        timeoutLongButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getTimeoutDelay() == config::timeoutNever; });
        timeoutNeverButton_->drawName(g, Justification::centredLeft);
        
        if (!manager_->isPlugin() && SystemStats::getOperatingSystemType() != SystemStats::iOS)
        {
            // window position
            
            y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
            
            g.setColour(theme.colorData);
            g.setFont(theme.fontLabel());
            g.drawText("Window Position",
                       sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                       getWidth(), theme.labelHeight(),
                       Justification::centredLeft, true);
            
            g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
            setSettingOptionFont(g, [&settings] () { return settings.getWindowPosition() == WindowPosition::windowRegular; });
            windowRegularButton_->drawName(g, Justification::centredLeft);
            setSettingOptionFont(g, [&settings] () { return settings.getWindowPosition() == WindowPosition::windowAlwaysOnTop; });
            windowAlwaysOnTopButton_->drawName(g, Justification::centredLeft);
        }
        
        if (!manager_->isPlugin())
        {
            y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
            g.setColour(theme.colorData);
            g.setFont(theme.fontLabel());
            g.drawText("Idle Devices", sm::scaled(layout::SETTINGS_LEFT_MARGIN), y_offset,
                       getWidth(), theme.labelHeight(), Justification::centredLeft, true);
            g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
            setSettingOptionFont(g, [&settings] { return !settings.isAutoHideInactiveDevices(); });
            keepButton_->drawName(g, Justification::centredLeft);
            setSettingOptionFont(g, [&settings] { return settings.isAutoHideInactiveDevices(); });
            autoHideButton_->drawName(g, Justification::centredLeft);
        }

        // control graph height
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Control Graph Height",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        setSettingOptionFont(g, [&settings] () { return settings.getControlGraphHeight() == config::graphCompact; });
        graphCompactButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getControlGraphHeight() == config::graphMedium; });
        graphMediumButton_->drawName(g, Justification::centredLeft);
        setSettingOptionFont(g, [&settings] () { return settings.getControlGraphHeight() == config::graphLarge; });
        graphLargeButton_->drawName(g, Justification::centredLeft);
        
        // active theme
        
        y_offset += theme.linePosition(layout::SETTINGS_SECTION_LINES);
        
        g.setColour(theme.colorData);
        g.setFont(theme.fontLabel());
        g.drawText("Active Theme",
                   sm::scaled(sm::layout::SETTINGS_LEFT_MARGIN), y_offset,
                   getWidth(), theme.labelHeight(),
                   Justification::centredLeft, true);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        g.setFont(theme.fontData());
        loadThemeButton_->drawName(g, Justification::centredLeft);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        g.setFont(theme.fontData());
        saveThemeButton_->drawName(g, Justification::centredLeft);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        g.setFont(theme.fontData());
        randomThemeButton_->drawName(g, Justification::centredLeft);
        
        g.setColour(theme.colorData.withAlpha(palette::optionAlpha));
        g.setFont(theme.fontData());
        resetThemeButton_->drawName(g, Justification::centredLeft);
        
        // theme colours
        
        g.setColour(theme.colorBackground);
        g.fillEllipse(colorBackgroundButton_->getBoundsForDrawing());
        g.setColour(theme.colorBackground.contrasting());
        g.drawEllipse(colorBackgroundButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorSidebar);
        g.fillEllipse(colorSidebarButton_->getBoundsForDrawing());
        g.setColour(theme.colorSidebar.contrasting());
        g.drawEllipse(colorSidebarButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorSeparator);
        g.fillEllipse(colorSeparatorButton_->getBoundsForDrawing());
        g.setColour(theme.colorSeparator.contrasting());
        g.drawEllipse(colorSeparatorButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorTrack);
        g.fillEllipse(colorTrackButton_->getBoundsForDrawing());
        g.setColour(theme.colorTrack.contrasting());
        g.drawEllipse(colorTrackButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorLabel);
        g.fillEllipse(colorLabelButton_->getBoundsForDrawing());
        g.setColour(theme.colorLabel.contrasting());
        g.drawEllipse(colorLabelButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorData);
        g.fillEllipse(colorDataButton_->getBoundsForDrawing());
        g.setColour(theme.colorData.contrasting());
        g.drawEllipse(colorDataButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorPositive);
        g.fillEllipse(colorPositiveButton_->getBoundsForDrawing());
        g.setColour(theme.colorPositive.contrasting());
        g.drawEllipse(colorPositiveButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorNegative);
        g.fillEllipse(colorNegativeButton_->getBoundsForDrawing());
        g.setColour(theme.colorNegative.contrasting());
        g.drawEllipse(colorNegativeButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        g.setColour(theme.colorController);
        g.fillEllipse(colorControllerButton_->getBoundsForDrawing());
        g.setColour(theme.colorController.contrasting());
        g.drawEllipse(colorControllerButton_->getBoundsForDrawing(), layout::SWATCH_STROKE);
        
        // close button
        
        auto close_svg = closeSvg_->createCopy();
        close_svg->replaceColour(Colours::black, theme.colorController);
        closeButton_->drawDrawable(g, *close_svg);
    }
    
    void buttonClicked(Button* buttonThatWasClicked)
    {
        auto& settings = manager_->getSettings();
        auto& theme = settings.getTheme();
        
        if (buttonThatWasClicked == octaveLowButton_.get())
        {
            settings.setOctaveMiddleC(config::octaveLow);
            repaint();
        }
        else if (buttonThatWasClicked == octaveMiddleButton_.get())
        {
            settings.setOctaveMiddleC(config::octaveMiddle);
            repaint();
        }
        else if (buttonThatWasClicked == octaveHighButton_.get())
        {
            settings.setOctaveMiddleC(config::octaveHigh);
            repaint();
        }
        else if (buttonThatWasClicked == notesNameButton_.get())
        {
            settings.setNoteFormat(NoteFormat::formatName);
            repaint();
        }
        else if (buttonThatWasClicked == notesNumberButton_.get())
        {
            settings.setNoteFormat(NoteFormat::formatNumber);
            repaint();
        }
        else if (buttonThatWasClicked == numbersDecButton_.get())
        {
            settings.setNumberFormat(NumberFormat::formatDecimal);
            repaint();
        }
        else if (buttonThatWasClicked == numbersHexButton_.get())
        {
            settings.setNumberFormat(NumberFormat::formatHexadecimal);
            repaint();
        }
        else if (buttonThatWasClicked == timeoutShortButton_.get())
        {
            settings.setTimeoutDelay(config::timeoutShort);
            repaint();
        }
        else if (buttonThatWasClicked == timeoutMediumButton_.get())
        {
            settings.setTimeoutDelay(config::timeoutMedium);
            repaint();
        }
        else if (buttonThatWasClicked == timeoutLongButton_.get())
        {
            settings.setTimeoutDelay(config::timeoutLong);
            repaint();
        }
        else if (buttonThatWasClicked == timeoutNeverButton_.get())
        {
            settings.setTimeoutDelay(config::timeoutNever);
            repaint();
        }
        else if (buttonThatWasClicked == keepButton_.get() || buttonThatWasClicked == autoHideButton_.get())
        {
            settings.setAutoHideInactiveDevices(buttonThatWasClicked == autoHideButton_.get());
            repaint();
        }
        else if (buttonThatWasClicked == windowRegularButton_.get())
        {
            settings.setWindowPosition(WindowPosition::windowRegular);
            repaint();
        }
        else if (buttonThatWasClicked == windowAlwaysOnTopButton_.get())
        {
            settings.setWindowPosition(WindowPosition::windowAlwaysOnTop);
            repaint();
        }
        else if (buttonThatWasClicked == graphCompactButton_.get())
        {
            settings.setControlGraphHeight(config::graphCompact);
            repaint();
        }
        else if (buttonThatWasClicked == graphMediumButton_.get())
        {
            settings.setControlGraphHeight(config::graphMedium);
            repaint();
        }
        else if (buttonThatWasClicked == graphLargeButton_.get())
        {
            settings.setControlGraphHeight(config::graphLarge);
            repaint();
        }
        else if (buttonThatWasClicked == loadThemeButton_.get())
        {
            loadThemeChooser_->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& chooser)
                                           {
                if (chooser.getURLResults().isEmpty())
                {
                    return;
                }
                
                auto url = chooser.getURLResult();
                std::unique_ptr<InputStream> stream(URLInputSource(url).createInputStream());
                if (stream && manager_->getSettings().getTheme().parseXml(stream->readEntireStreamAsString()))
                    manager_->invalidateTheme();
            });
        }
        else if (buttonThatWasClicked == saveThemeButton_.get())
        {
            saveThemeChooser_.reset(new FileChooser("Please choose where to save the theme...", File::getSpecialLocation(File::userHomeDirectory).getChildFile(String(config::themeFileStem) + config::themeExtension), String("*") + config::themeExtension, true, false, manager_->getTopLevelComponent()));
            saveThemeChooser_->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& chooser)
                                           {
                if (chooser.getURLResults().isEmpty())
                {
                    return;
                }
                
                auto url = chooser.getURLResult();
                if (url.getLocalFile().existsAsFile())
                {
                    url.getLocalFile().deleteFile();
                }
                
                auto outputStream = url.createOutputStream();
                outputStream->writeText(manager_->getSettings().getTheme().generateXml(), false, false, nullptr);
            });
        }
        else if (buttonThatWasClicked == randomThemeButton_.get())
        {
            manager_->getSettings().getTheme().randomize();
            manager_->invalidateTheme();
            return;
        }
        else if (buttonThatWasClicked == resetThemeButton_.get())
        {
            manager_->getSettings().getTheme().reset();
            manager_->invalidateTheme();
            return;
        }
        else if (buttonThatWasClicked == colorBackgroundButton_.get())
        {
            popupColorSelector(colorValueBackground_, buttonThatWasClicked, theme.colorBackground);
        }
        else if (buttonThatWasClicked == colorSidebarButton_.get())
        {
            popupColorSelector(colorValueSidebar_, buttonThatWasClicked, theme.colorSidebar);
        }
        else if (buttonThatWasClicked == colorSeparatorButton_.get())
        {
            popupColorSelector(colorValueSeparator_, buttonThatWasClicked, theme.colorSeparator);
        }
        else if (buttonThatWasClicked == colorTrackButton_.get())
        {
            popupColorSelector(colorValueTrack_, buttonThatWasClicked, theme.colorTrack);
        }
        else if (buttonThatWasClicked == colorLabelButton_.get())
        {
            popupColorSelector(colorValueLabel_, buttonThatWasClicked, theme.colorLabel);
        }
        else if (buttonThatWasClicked == colorDataButton_.get())
        {
            popupColorSelector(colorValueData_, buttonThatWasClicked, theme.colorData);
        }
        else if (buttonThatWasClicked == colorPositiveButton_.get())
        {
            popupColorSelector(colorValuePositive_, buttonThatWasClicked, theme.colorPositive);
        }
        else if (buttonThatWasClicked == colorNegativeButton_.get())
        {
            popupColorSelector(colorValueNegative_, buttonThatWasClicked, theme.colorNegative);
        }
        else if (buttonThatWasClicked == colorControllerButton_.get())
        {
            popupColorSelector(colorValueController_, buttonThatWasClicked, theme.colorController);
        }
        else if (buttonThatWasClicked == colorSidebarButton_.get())
        {
        }
        else if (buttonThatWasClicked == closeButton_.get())
        {
            manager_->commitThemePreview();
            owner_->setVisible(false);
        }
        
        manager_->applySettings();
    }
    
    void popupColorSelector(Value& colorValue, Button* colorButton, Colour& color)
    {
        colorValue.setValue(color.toDisplayString(true));
        CallOutBox::launchAsynchronously(std::make_unique<PopupColourSelector>(colorValue),
                                         colorButton->getScreenBounds(), manager_->getTopLevelComponent());
        
    }
    
    void valueChanged(Value& value)
    {
        auto& theme = manager_->getSettings().getTheme();
        
        if (value.refersToSameSourceAs(colorValueBackground_))
        {
            theme.colorBackground = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueSidebar_))
        {
            theme.colorSidebar = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueSeparator_))
        {
            theme.colorSeparator = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueTrack_))
        {
            theme.colorTrack = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueLabel_))
        {
            theme.colorLabel = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueData_))
        {
            theme.colorData = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValuePositive_))
        {
            theme.colorPositive = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueNegative_))
        {
            theme.colorNegative = Colour::fromString(value.toString());
        }
        else if (value.refersToSameSourceAs(colorValueController_))
        {
            theme.colorController = Colour::fromString(value.toString());
        }
        
        manager_->invalidateTheme(false);
    }
    
    SettingsComponent* const owner_;
    SettingsManager* const manager_;
    
    std::unique_ptr<PaintedButton> octaveLowButton_;
    std::unique_ptr<PaintedButton> octaveMiddleButton_;
    std::unique_ptr<PaintedButton> octaveHighButton_;
    std::unique_ptr<PaintedButton> notesNameButton_;
    std::unique_ptr<PaintedButton> notesNumberButton_;
    std::unique_ptr<PaintedButton> numbersDecButton_;
    std::unique_ptr<PaintedButton> numbersHexButton_;
    std::unique_ptr<PaintedButton> timeoutShortButton_;
    std::unique_ptr<PaintedButton> timeoutMediumButton_;
    std::unique_ptr<PaintedButton> timeoutLongButton_;
    std::unique_ptr<PaintedButton> timeoutNeverButton_;
    std::unique_ptr<PaintedButton> keepButton_;
    std::unique_ptr<PaintedButton> autoHideButton_;
    std::unique_ptr<PaintedButton> windowRegularButton_;
    std::unique_ptr<PaintedButton> windowAlwaysOnTopButton_;
    std::unique_ptr<PaintedButton> graphCompactButton_;
    std::unique_ptr<PaintedButton> graphMediumButton_;
    std::unique_ptr<PaintedButton> graphLargeButton_;
    std::unique_ptr<PaintedButton> loadThemeButton_;
    std::unique_ptr<PaintedButton> saveThemeButton_;
    std::unique_ptr<PaintedButton> randomThemeButton_;
    std::unique_ptr<PaintedButton> resetThemeButton_;
    std::unique_ptr<PaintedButton> colorBackgroundButton_;
    std::unique_ptr<PaintedButton> colorSidebarButton_;
    std::unique_ptr<PaintedButton> colorSeparatorButton_;
    std::unique_ptr<PaintedButton> colorTrackButton_;
    std::unique_ptr<PaintedButton> colorLabelButton_;
    std::unique_ptr<PaintedButton> colorDataButton_;
    std::unique_ptr<PaintedButton> colorPositiveButton_;
    std::unique_ptr<PaintedButton> colorNegativeButton_;
    std::unique_ptr<PaintedButton> colorControllerButton_;
    std::unique_ptr<PaintedButton> closeButton_;
    
    Value colorValueBackground_;
    Value colorValueSidebar_;
    Value colorValueSeparator_;
    Value colorValueTrack_;
    Value colorValueLabel_;
    Value colorValueData_;
    Value colorValuePositive_;
    Value colorValueNegative_;
    Value colorValueController_;
    
    std::unique_ptr<FileChooser> loadThemeChooser_;
    std::unique_ptr<FileChooser> saveThemeChooser_;
    
    std::unique_ptr<Drawable> closeSvg_ = Drawable::createFromImageData(BinaryData::close_svg, BinaryData::close_svgSize);
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Pimpl)
};

SettingsComponent::SettingsComponent(SettingsManager* m) : pimpl_(new Pimpl(this, m)) {
    updateDimensions();
    resized();
}
SettingsComponent::~SettingsComponent() = default;

void SettingsComponent::paint(Graphics& g) { pimpl_->paint(g); }
void SettingsComponent::resized()          { pimpl_->resized(); }
void SettingsComponent::updateDimensions() { pimpl_->updateDimensions(); }
}
