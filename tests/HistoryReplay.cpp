// Standalone stress probe for graph storage and locking, without JUCE or a graphics backend.
#include "../Source/GraphHistory.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>
struct Point { long long ms; int value; };
using Clock = std::chrono::steady_clock;
using Durations = std::vector<long long>;
long long ns(Clock::time_point a, Clock::time_point b)
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(b-a).count();
}
void report(const char* label, Durations values)
{
    std::sort(values.begin(),values.end());
    std::printf("%s p95/max ns %lld/%lld\n", label, values[values.size()*95/100],values.back());
}
int main()
{
    std::array<std::vector<Point>,64> rows;
    std::mutex mutex;
    Durations waits, holds, frames;
    volatile long long checksum = 0;
    std::thread producer([&] {
        for (int i=0; i<160000; ++i)
        {
            const auto before = Clock::now();
            std::unique_lock<std::mutex> lock(mutex);
            const auto acquired = Clock::now();
            auto& row = rows[i%64];
            Point p{1+i/10,i};
#ifdef BASELINE
            row.insert(row.begin(),p);
#else
            showmidi::recordGraphSample(row,p,[](Point v){return v.ms;});
#endif
            lock.unlock();
            const auto released = Clock::now();
            waits.push_back(ns(before,acquired));
            holds.push_back(ns(acquired,released));
        }
    });
    std::vector<Point> snapshot;
    snapshot.reserve(showmidi::graphCapacity);
    for (int frame=0; frame<600; ++frame)
    {
        auto begin = Clock::now();
        for (auto& row:rows)
        {
            std::unique_lock<std::mutex> lock(mutex);
#ifdef BASELINE
            for (auto p:row) checksum = checksum + p.value;
#else
            snapshot = row;
            lock.unlock();
            for (auto p:snapshot) checksum = checksum + p.value;
#endif
        }
        frames.push_back(ns(begin,Clock::now()));
        std::this_thread::sleep_for(std::chrono::microseconds(50));
    }
    producer.join();
#ifdef BASELINE
    for(int i=0; i<64; ++i) assert(rows[i].front().value == 160000-64+i);
#else
    for(int i=0; i<64; ++i) assert(rows[i].back().value == 160000-64+i);
#endif
    std::printf("samples/row %zu\n",rows.front().size());
    report("producer wait",waits);
    report("update incl unlock",holds);
    report("frame scan",frames);
}
