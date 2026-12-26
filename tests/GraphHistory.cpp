#include "../Source/GraphHistory.h"
#include <cassert>

int main()
{
    std::vector<long long> samples;
    auto record = [&](long long ms) {
        showmidi::recordGraphSample(samples,ms,[](long long t){return t;});
        assert(samples.size() <= showmidi::graphCapacity);
        assert(samples.back() == ms);
    };
    assert(samples.empty());
    record(1);
    constexpr auto unit = showmidi::graphUnitMs;
    record(unit);
    assert(samples.size() == 1);
    record(unit + 1);
    assert(samples.size() == 2);
    const auto gap = static_cast<long long>(showmidi::graphCapacity + 2) * unit;
    record(gap);
    assert(samples.size() == 2 && samples.front() == unit + 1);
    for (auto i = gap + 1; i < gap * 3; ++i) record(i);
    assert(samples.size() == showmidi::graphCapacity);
    for (std::size_t i=1; i<samples.size(); ++i)
        assert(samples[i] > samples[i-1]);
    record(3);
    assert(samples.size() == 1);
}
