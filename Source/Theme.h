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
#include "Settings.h"

#include <JuceHeader.h>

namespace showmidi
{
    struct Theme
    {
        static Theme getDefault();
        
        int lineHeight();
        int linePosition(float);
        int getSidebarExpandedWidth();
        
        Font fontLabel();
        int labelHeight();
        Font fontData();
        int dataHeight();
        
        String generateXml();
        bool parseXml(const String&);
        
        void randomize();
        void reset();
        
        static String convertSvgColor(const String&);

        Colour colorBackground;
        Colour colorSidebar;
        Colour colorSeparator;
        Colour colorTrack;
        Colour colorLabel;
        Colour colorData;
        Colour colorPositive;
        Colour colorNegative;
        Colour colorController;
    };
    
    static const Theme THEME_DARK =
    {
        Colour(palette::dark::colorBackground),
        Colour(palette::dark::colorSidebar),
        Colour(palette::dark::colorSeparator),
        Colour(palette::dark::colorTrack),
        Colour(palette::dark::colorLabel),
        Colour(palette::dark::colorData),
        Colour(palette::dark::colorPositive),
        Colour(palette::dark::colorNegative),
        Colour(palette::dark::colorController)
    };
    
    static const Theme THEME_LIGHT =
    {
        Colour(palette::light::colorBackground),
        Colour(palette::light::colorSidebar),
        Colour(palette::light::colorSeparator),
        Colour(palette::light::colorTrack),
        Colour(palette::light::colorLabel),
        Colour(palette::light::colorData),
        Colour(palette::light::colorPositive),
        Colour(palette::light::colorNegative),
        Colour(palette::light::colorController)
    };
}
