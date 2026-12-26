// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "LayoutConstants.h"
#include <algorithm>
#include <cstdint>
#include <limits>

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
        const double value = static_cast<double>(logical) * scale;
        if (!(value > 0.0))
            return 0;
        constexpr auto limit = std::numeric_limits<int>::max();
        return value >= limit ? limit : static_cast<int>(value);
    }

    constexpr int span(int left, int right) const noexcept
    {
        const int end = std::max(0, std::min(availablePixels, x(right)));
        return std::max(0, end - x(left));
    }

    constexpr int rowWidthFrom(int left, int rightPad = 0) const noexcept
    {
        const auto right = static_cast<std::int64_t>(logicalWidth) - rightPad;
        constexpr auto limit = std::numeric_limits<int>::max();
        return span(left, static_cast<int>(std::clamp<std::int64_t>(right, 0, limit)));
    }

    constexpr bool stackControllers() const noexcept
    {
        return rowWidthFrom(layout::X_CC, layout::X_CC_DATA) < x(layout::MIN_CONTROLLER_WIDTH);
    }

    constexpr int controllerLeft() const noexcept
    {
        return stackControllers() ? layout::X_CHANNEL : layout::X_CC;
    }

    constexpr int headerLeft() const noexcept { return layout::X_CHANNEL; }
    constexpr int headerWidth() const noexcept
    {
        return rowWidthFrom(headerLeft(), layout::X_PARAM_DATA);
    }
};
}
