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
#include "Theme.h"

#include <JuceHeader.h>

#include "DetectDevice.h"
#include "DpiScaling.h"
#include "LayoutConstants.h"

namespace showmidi
{
    Theme Theme::getDefault()
    {
        return Desktop::getInstance().isDarkModeActive() ? THEME_DARK : THEME_LIGHT;
    }

    int Theme::lineHeight()
    {
#if JUCE_IOS
        auto orientation = Desktop::getInstance().getCurrentOrientation();
        if (isiPhone() && (orientation == Desktop::rotatedClockwise || orientation == Desktop::rotatedAntiClockwise))
        {
            return layout::LINE_HEIGHT_NARROW;
        }
#endif
        return layout::LINE_HEIGHT_NORMAL;
    }
    
    int Theme::getSidebarExpandedWidth()
    {
#if JUCE_IOS
        auto orientation = Desktop::getInstance().getCurrentOrientation();
        if (isiPhone() && (orientation == Desktop::upright || orientation == Desktop::upsideDown))
        {
            return layout::SIDEBAR_EXPANDED_WIDTH_NARROW;
        }
#endif
        return layout::SIDEBAR_EXPANDED_WIDTH;
    }

    int Theme::linePosition(float number)
    {
        return (int)(lineHeight() * number);
    }

    Font Theme::fontLabel()
    {
#if JUCE_MAJOR_VERSION >= 8
        return Font(FontOptions(sm::scaled(sm::layout::FONT_SIZE), Font::bold)
                        .withMetricsKind(TypefaceMetricsKind::legacy));
#else
        return Font(sm::scaled(sm::layout::FONT_SIZE), Font::bold);
#endif
    }

    int Theme::labelHeight()
    {
        return (int)fontLabel().getHeight();
    }
    
    Font Theme::fontData()
    {
#if JUCE_MAJOR_VERSION >= 8
        return Font(FontOptions(sm::scaled(sm::layout::FONT_SIZE), Font::italic)
                        .withMetricsKind(TypefaceMetricsKind::legacy));
#else
        return Font(sm::scaled(sm::layout::FONT_SIZE), Font::italic);
#endif
    }

    int Theme::dataHeight()
    {
        return (int)fontData().getHeight();
    }
    
    String Theme::generateXml()
    {
        String result = R"(<svg width="96px" height="64px" xmlns="http://www.w3.org/2000/svg" baseProfile="full" version="1.1">
  <rect width='96' height='64'  id='background' fill='#{background}'></rect>
  <circle cx='24' cy='24' r='8' id='sidebar'    fill='#{sidebar}'></circle>
  <circle cx='40' cy='24' r='8' id='seperator'  fill='#{seperator}'></circle>
  <circle cx='56' cy='24' r='8' id='track'      fill='#{track}'></circle>
  <circle cx='72' cy='24' r='8' id='label'      fill='#{label}'></circle>
  <circle cx='24' cy='40' r='8' id='data'       fill='#{data}'></circle>
  <circle cx='40' cy='40' r='8' id='positive'   fill='#{positive}'></circle>
  <circle cx='56' cy='40' r='8' id='negative'   fill='#{negative}'></circle>
  <circle cx='72' cy='40' r='8' id='controller' fill='#{controller}'></circle>
</svg>)";
        result = result.replace("{background}",  colorBackground.toDisplayString(false));
        result = result.replace("{sidebar}",     colorSidebar.toDisplayString(false));
        result = result.replace("{seperator}",   colorSeparator.toDisplayString(false));
        result = result.replace("{track}",       colorTrack.toDisplayString(false));
        result = result.replace("{label}",       colorLabel.toDisplayString(false));
        result = result.replace("{data}",        colorData.toDisplayString(false));
        result = result.replace("{positive}",    colorPositive.toDisplayString(false));
        result = result.replace("{negative}",    colorNegative.toDisplayString(false));
        result = result.replace("{controller}",  colorController.toDisplayString(false));
        
        return result;
    }
    
    bool Theme::parseXml(const String& content)
    {
        Theme candidate = *this;
        bool matched = false;
        XmlDocument xml(content);
        std::unique_ptr<XmlElement> svg = xml.getDocumentElement();
        if (svg && svg->getTagName().toLowerCase() == "svg")
        {
            for (auto* element : svg->getChildIterator())
            {
                auto id = element->getStringAttribute("id", "").toLowerCase();
                auto fill = convertSvgColor(element->getStringAttribute("fill", "").toLowerCase());
                // Parse into a copy so a bad swatch never leaves a partial theme.
                Colour* target = nullptr;
                if (id == "background") target = &candidate.colorBackground;
                else if (id == "sidebar") target = &candidate.colorSidebar;
                else if (id == "seperator") target = &candidate.colorSeparator;
                else if (id == "track") target = &candidate.colorTrack;
                else if (id == "label") target = &candidate.colorLabel;
                else if (id == "data") target = &candidate.colorData;
                else if (id == "positive") target = &candidate.colorPositive;
                else if (id == "negative") target = &candidate.colorNegative;
                else if (id == "controller") target = &candidate.colorController;
                else if (id == "f_high") target = &candidate.colorData;
                else if (id == "f_med") target = &candidate.colorLabel;
                else if (id == "f_low") target = &candidate.colorController;
                else if (id == "f_inv") target = &candidate.colorPositive;
                else if (id == "b_high") target = &candidate.colorTrack;
                else if (id == "b_med") target = &candidate.colorSeparator;
                else if (id == "b_low") target = &candidate.colorSidebar;
                else if (id == "b_inv") target = &candidate.colorNegative;
                else if (id == "separator") target = &candidate.colorSeparator;
                if (target == nullptr) continue;
                if (fill.isEmpty()) return false;
                *target = Colour::fromString(fill);
                matched = true;
            }
        }
        if (matched) *this = candidate;
        return matched;
    }

    String Theme::convertSvgColor(const String& colour)
    {
        if (colour.length() != 7 || !colour.startsWith("#") || !colour.substring(1).containsOnly("0123456789abcdefABCDEF"))
        {
            return String();
        }
        
        return String("ff") + colour.substring(1);
    }
    
    static Random colorRandom;
    static Colour randomColor()
    {
        return Colour((uint8)colorRandom.nextInt(255), (uint8)colorRandom.nextInt(255), (uint8)colorRandom.nextInt(255));
    }
    
    struct YIQ
    {
        YIQ(Colour c) noexcept
        {
            auto r = c.getFloatRed();
            auto g = c.getFloatGreen();
            auto b = c.getFloatBlue();

            y = 0.2999f * r + 0.5870f * g + 0.1140f * b;
            i = 0.5957f * r - 0.2744f * g - 0.3212f * b;
            q = 0.2114f * r - 0.5225f * g - 0.3113f * b;
            alpha = c.getFloatAlpha();
        }

        float y = 0.0f, i = 0.0f, q = 0.0f, alpha = 0.0f;
    };

    void Theme::randomize()
    {
        colorBackground = randomColor();
        colorSidebar = randomColor();
        colorSeparator = randomColor();
        do
        {
            colorLabel = randomColor();
        }
        while (std::abs(YIQ(colorSidebar).y - YIQ(colorLabel).y) < palette::minContrast);
        do
        {
            colorData = randomColor();
        }
        while (std::abs(YIQ(colorBackground).y - YIQ(colorData).y) < palette::minContrast);
        colorPositive = randomColor();
        colorNegative = randomColor();
        colorController = randomColor();
    };

    void Theme::reset()
    {
        *this = Theme::getDefault();
    }
}
