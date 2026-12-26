// SPDX-License-Identifier: GPL-3.0-or-later
#include "../Source/DeviceLayout.h"
#include <cassert>
#include <limits>

int main()
{
    using showmidi::DeviceLayout;
    constexpr DeviceLayout baseline {1.f, 150, 150};
    static_assert(baseline.headerLeft() == 23 && baseline.headerWidth() == 103);
    static_assert(baseline.stackControllers());
    static_assert(baseline.rowWidthFrom(baseline.controllerLeft(), 24) == 103);
    static_assert(!DeviceLayout{1.f, 320, 320}.stackControllers());
    constexpr int limit = std::numeric_limits<int>::max();
    constexpr DeviceLayout extreme {2.f, limit, limit};
    static_assert(extreme.x(limit) == limit);
    static_assert(extreme.rowWidthFrom(0, -limit) == limit);
    static_assert(extreme.rowWidthFrom(limit, limit) == 0);
    static_assert(DeviceLayout{1.f, -1}.headerWidth() == 0);
    for (float scale : {1.f, 1.25f, 1.5f, 2.f})
        for (int width : {0, 12, 84, 150, 320})
            for (int available = 0; available <= 640; ++available)
            {
                DeviceLayout row {scale, available, width};
                assert(row.span(80, 40) == 0);
                assert(row.span(23, 23) == 0);
                assert(row.headerWidth() == row.span(23, width - 24));
                assert(row.headerLeft() == 23);
                assert(row.span(0, 23) + row.span(23, 126) == row.span(0, 126));
                const int left = row.controllerLeft();
                const int span = row.rowWidthFrom(left, 24);
                assert(span >= 0 && (span == 0 || row.x(left) + span <= available));
                assert(row.headerWidth() == 0 || row.x(row.headerLeft()) + row.headerWidth() <= available);
            }
}
