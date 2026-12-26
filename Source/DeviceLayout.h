// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "LayoutConstants.h"
#include <algorithm>

namespace showmidi
{
/** Horizontal metrics for one paint pass. Inputs are logical unless marked otherwise. */
struct DeviceLayout
{
    float scale;
    int availablePixels;
    int logicalWidth = layout::STANDARD_WIDTH;

    constexpr int x(int logical) const noexcept
    {
        return static_cast<int>(static_cast<float>(logical) * scale);
    }

    constexpr int span(int left, int right) const noexcept
    {
        return std::max(0, std::min(availablePixels, x(right)) - x(left));
    }

    constexpr int rowWidthFrom(int left, int rightPad = 0) const noexcept
    {
        return span(left, logicalWidth - rightPad);
    }

    constexpr bool stackControllers() const noexcept
    {
        return rowWidthFrom(layout::X_CC, layout::X_CC_DATA) < x(16);
    }

    constexpr int controllerLeft() const noexcept
    {
        return stackControllers() ? layout::X_CHANNEL : layout::X_CC;
    }

    constexpr int headerLeft() const noexcept { return layout::X_CHANNEL + layout::X_SEPARATOR; }
    constexpr int headerWidth() const noexcept
    {
        return rowWidthFrom(headerLeft(), layout::X_PARAM_DATA - layout::X_SEPARATOR);
    }
};
}
