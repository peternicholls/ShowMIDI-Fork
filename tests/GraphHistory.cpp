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
    record(50);
    assert(samples.size() == 1);
    record(51);
    assert(samples.size() == 2);
    record(99999);
    assert(samples.size() == 2 && samples.front() == 51);
    for (int i=100000; i<1000000; ++i) record(i);
    assert(samples.size() == showmidi::graphCapacity);
    for (std::size_t i=1; i<samples.size(); ++i)
        assert(samples[i] > samples[i-1]);
    record(3);
    assert(samples.size() == 1);
}
