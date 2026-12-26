#pragma once
#include "Settings.h"

#include <cstddef>
#include <vector>

namespace showmidi
{
    // Keep the last sample per column and one predecessor for sustained values.
    template<typename Sample, typename Millis>
    void recordGraphSample(std::vector<Sample>& samples, const Sample& point, Millis millis)
    {
        const auto now = millis(point);
        if (!samples.empty() && now < millis(samples.back()))
            samples.clear(); // wall clock moved backwards
        const auto bucket = [](auto ms) { return (ms + graphUnitMs - 1) / graphUnitMs; };
        if (!samples.empty() && bucket(millis(samples.back())) == bucket(now))
        {
            samples.back() = point;
            return;
        }

        const auto cutoff = bucket(now) - static_cast<long long>(graphCapacity - 1);
        std::size_t remove = 0;
        while (remove + 1 < samples.size() && bucket(millis(samples[remove + 1])) <= cutoff)
            ++remove;
        if (remove)
            samples.erase(samples.begin(), samples.begin() + remove);
        samples.push_back(point);
    }
}
