// SPDX-License-Identifier: GPL-3.0-or-later
#include "../Source/MidiDisplayQueue.h"
#include <atomic>
#include <cassert>
#include <thread>
#include <iostream>
using namespace showmidi;

int main()
{
    MidiDisplayQueue q;
    std::uint8_t note[] { 0x90, 64, 100 };
    assert(!q.push(0, note, 3, 0, 0));
    auto first = q.attach();
    assert(q.push(first, note, 3, 0, 0));
    q.detach(first);
    auto token = q.attach();
    q.detach(first); // late destruction of a replaced editor
    assert(!q.push(first, note, 3, 0, 1));
    assert(q.session() == token);
    assert(q.drain(token, [](auto&) { assert(false); }));

    constexpr int messageSize = DisplayEvent::preview + 4096;
    std::uint8_t sysex[messageSize] { 0xf0 };
    sysex[DisplayEvent::preview] = 51;
    sysex[messageSize - 1] = 0xf7;
    assert(q.push(token, sysex, messageSize, 12.5, 700));
    sysex[DisplayEvent::preview] = 0;
    int seen = 0;
    assert(q.drain(token, [&](const DisplayEvent& e) {
        assert(e.size == messageSize && e.bytes[DisplayEvent::preview] == 51 && e.timestamp == 12.5 && e.arrivalMs == 700);
        ++seen;
    }));
    assert(seen == 1);
    for (unsigned i = 0; i < q.capacity; ++i)
        assert(q.push(token, note, 3, 0, i));
    assert(!q.push(token, note, 3, 0, 0) && q.dropped() == 1);
    assert(!q.drain(token, [](auto&) { assert(false); }));

    // Lossless concurrent replay with bounded producer lead on the test side.
    constexpr int total = 200000;
    std::atomic<int> consumed {0};
    std::thread producer([&] {
        for (int i = 0; i < total; ++i)
        {
            while (i - consumed.load() >= static_cast<int>((q.capacity + 1) / 2)) std::this_thread::yield();
            note[0] = static_cast<std::uint8_t>(0x90 + i % 16);
            assert(q.push(token, note, 3, i, i));
        }
    });
    int next = 0;
    while (next < total)
    {
        assert(q.drain(token, [&](const DisplayEvent& e) {
            assert(e.arrivalMs == next && e.bytes[0] == 0x90 + next % 16);
            ++next;
        }));
        consumed.store(next);
    }
    producer.join();
    assert(q.dropped() == 1);

    std::atomic<bool> stop {false};
    std::atomic<unsigned> blocks {0};
    std::thread audio([&] {
        while (!stop.load())
        {
            const auto block = q.session();
            for (int i = 0; i < 32; ++i)
                q.push(block, note, 3, i, block);
            ++blocks;
        }
    });
    for (int i = 0; i < 2000; ++i)
    {
        auto before = blocks.load();
        while (before == blocks.load()) std::this_thread::yield();
        q.drain(token, [&](const DisplayEvent& e) { assert(e.arrivalMs == token); });
        if (i % 2) q.detach(token);
        token = q.attach();
    }
    stop.store(true);
    audio.join();
    token = q.attach();
    assert(q.push(token, note, 3, 0, 123));
    assert(q.drain(token, [&](const DisplayEvent& e) { assert(e.arrivalMs == 123); ++seen; }));
    assert(seen == 2);
    std::cout << "Passed ordered replay, overflow, SysEx and 2000 reset/reopen cycles\n";
}
