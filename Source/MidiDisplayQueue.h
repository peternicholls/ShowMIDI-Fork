// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "Settings.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace showmidi
{
// One producer (one MIDI input or one processor), one message-thread reader.
// Never retain host buffers, component pointers or variable-length SysEx data.
struct DisplayEvent
{
    static constexpr int preview = config::sysexPreviewBytes;
    std::uint32_t session;
    std::int64_t arrivalMs;
    double timestamp;
    int size;
    std::uint8_t bytes[preview + 1]; // status and displayed payload
};

class MidiDisplayQueue
{
public:
    using Token = std::uint32_t;
    static_assert(std::atomic<Token>::is_always_lock_free);
    static constexpr Token capacity = config::queueCapacity;

    // Consumer only. Never reset the producer cursor. In-flight writes from
    // before a reset or editor replacement retain the old generation.
    Token attach() noexcept
    {
        active.store(0, std::memory_order_release);
        discard();
        if (++generation == 0) ++generation;
        active.store(generation, std::memory_order_release);
        return generation;
    }

    void detach(Token token) noexcept
    {
        if (session() == token) active.store(0, std::memory_order_release);
    }

    Token session() const noexcept { return active.load(std::memory_order_acquire); }
    Token dropped() const noexcept { return losses.load(std::memory_order_acquire); }

    // Producer only. Capture the token once at block entry.
    bool push(Token token, const std::uint8_t* data, int size, double timestamp,
              std::int64_t arrivalMs) noexcept
    {
        if (!token || token != session() || !data || size <= 0) return false;
        const auto pos = written.load(std::memory_order_relaxed);
        if (pos - read.load(std::memory_order_acquire) == capacity)
        {
            losses.fetch_add(1, std::memory_order_release);
            return false;
        }
        auto& slot = events[pos % capacity];
        slot.session = token;
        slot.arrivalMs = arrivalMs;
        slot.timestamp = timestamp;
        slot.size = size;
        const int count = size > DisplayEvent::preview + 1 ? DisplayEvent::preview + 1 : size;
        std::memcpy(slot.bytes, data, static_cast<std::size_t>(count));
        written.store(pos + 1, std::memory_order_release);
        return true;
    }

    // Bound work to the batch visible at entry. A lost note-off must not
    // leave a stuck note. On overrun discard the incomplete batch and notify
    // the consumer to clear its display. Host MIDI is always untouched.
    template<class Consume>
    bool drain(Token token, Consume consume)
    {
        if (!token || token != session()) return true;
        const auto end = written.load(std::memory_order_acquire);
        if (dropped() != observedLosses)
        {
            discard();
            return false;
        }
        auto pos = read.load(std::memory_order_relaxed);
        while (pos != end)
        {
            const auto& slot = events[pos % capacity];
            if (slot.session == token) consume(slot);
            read.store(++pos, std::memory_order_release);
        }
        return true;
    }

private:
    void discard() noexcept
    {
        observedLosses = dropped();
        read.store(written.load(std::memory_order_acquire), std::memory_order_release);
    }
    std::array<DisplayEvent, capacity> events {};
    std::atomic<Token> written {0}, read {0}, active {0}, losses {0};
    Token generation = 0, observedLosses = 0;
};
}
