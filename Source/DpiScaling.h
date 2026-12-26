//
//  Created by Peter Nicholls on 23/05/2025.
//  Copyright © 2025 Uwyn. All rights reserved.
//

#pragma once
/** Layout helpers for JUCE component coordinates.

 Desktop JUCE components and Graphics already use logical coordinates.
 The peer applies the display scale when rasterising. Multiplying layout
 dimensions by the primary display scale would apply it twice and would
 give the wrong size when a window moves to another display.

 Mobile keeps the existing scale policy until its layout is verified.
 */
#include <juce_gui_basics/juce_gui_basics.h>
#include "LayoutConstants.h"

namespace sm
{
    /** Scale for layout values in JUCE component coordinates. */
    inline float dpiScale() noexcept
    {
       #if JUCE_IOS || JUCE_ANDROID
        auto& displays = juce::Desktop::getInstance().getDisplays();
        if (auto* pd = displays.getPrimaryDisplay())
            return pd->scale;
       #endif
        return 1.0f;
    }

    /** Component coordinates already include JUCE's desktop transforms. */
    inline float dpiScale (const juce::Component& c) noexcept
    {
       #if JUCE_IOS || JUCE_ANDROID
        return c.getApproximateScaleFactorForComponent (&c);
       #else
        (void) c;
        return 1.0f;
       #endif
    }

    /** Scale any arithmetic value (int, float, double, etc.). */
    template <typename Numeric>
    inline Numeric scaled (Numeric value) noexcept
    {
        return static_cast<Numeric> (value * dpiScale());
    }

    /** Scale a value in the component’s coordinate space. */
    template <typename Numeric>
    inline Numeric scaled (Numeric value, const juce::Component& c) noexcept
    {
        return static_cast<Numeric> (value * dpiScale (c));
    }

    /** Convenience overload for rectangles (using main‑display scale). */
    inline juce::Rectangle<int> scaled (juce::Rectangle<int> r) noexcept
    {
        return { scaled (r.getX()),  scaled (r.getY()),
            scaled (r.getWidth()), scaled (r.getHeight()) };
    }

    /** Convenience overload for rectangles relative to a component. */
    inline juce::Rectangle<int> scaled (juce::Rectangle<int> r,
                                        const juce::Component& c) noexcept
    {
        return { scaled (r.getX(), c),  scaled (r.getY(), c),
            scaled (r.getWidth(), c), scaled (r.getHeight(), c) };
    }

    /** Get the standard MIDI device width, scaled for current DPI. */
    inline int getStandardWidth() noexcept
    {
        return scaled(::showmidi::layout::STANDARD_WIDTH);
    }

    /** Get the standard MIDI device width, scaled for a specific component's DPI. */
    inline int getStandardWidth(const juce::Component& c) noexcept
    {
        return scaled(::showmidi::layout::STANDARD_WIDTH, c);
    }

    /** Alias for layout constants namespace (new preferred way). */
    namespace layout = ::showmidi::layout;
} // namespace sm
