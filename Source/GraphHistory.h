#pragma once

#include <cstddef>
#include <vector>

namespace showmidi
{
    // Graph time runs in 50 ms columns. Keep the last sample mapping to each
    // column, plus one predecessor for a long sustained value at the left edge.
    constexpr int graphUnitMs = 50;
    constexpr std::size_t graphCapacity = 512;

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
