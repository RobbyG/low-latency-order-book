#pragma once

#include <lob/hardware_constants.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace lob {

// Single Producer Multiple Consumer Broadcast Ring Buffer (every consumer receives every element)

// head_ wraps because only the producer is using it (writing to it)
// the tails do not wrap because they need to be comparable to each other in-between multiple
// consumers

template <typename T, std::size_t Capacity, std::size_t ConsumerCount>
class alignas(cache_line_size) SpmcBroadcastRing {
    static_assert(std::is_trivially_copyable_v<T>,
                  "SpmcBroadcastRing only supports trivially copyable types");
    static_assert(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0,
                  "SpmcBroadcastRing capacity must be a power of two and at least 2");
    static_assert(ConsumerCount >= 1, "we must have at least 1 consumer");

  public:
    SpmcBroadcastRing() = default;

    SpmcBroadcastRing(const SpmcBroadcastRing &) = delete;
    SpmcBroadcastRing &operator=(const SpmcBroadcastRing &) = delete;
    SpmcBroadcastRing(SpmcBroadcastRing &&) = delete;
    SpmcBroadcastRing &operator=(SpmcBroadcastRing &&) = delete;

    [[nodiscard]] bool push(const T &value) noexcept {
        const auto current_head = head_.load(std::memory_order_relaxed);
        const std::size_t next_head = (current_head + 1) & mask;

        if (next_head == cached_tail_) {
            cached_tail_ = min_tail() & mask;
            if (next_head == cached_tail_) {
                return false;
            }
        }

        buffer_[current_head] = value;
        head_.store(next_head, std::memory_order_release);
        return true;
    }

    template <std::size_t ConsumerId> [[nodiscard]] bool pop(T &value) noexcept {
        static_assert(ConsumerId < ConsumerCount, "invalid consumer id");

        auto &consumer = consumers_[ConsumerId];
        auto &cached_head = consumer.cached_head;
        const auto tail = consumer.tail.load(std::memory_order_relaxed);
        const auto current_tail = tail & mask;

        if (current_tail == cached_head) {
            cached_head = head_.load(std::memory_order_acquire);
            if (current_tail == cached_head) {
                return false;
            }
        }

        value = buffer_[current_tail];
        consumer.tail.store(tail + 1, std::memory_order_release);
        return true;
    }

  private: // helpers
    std::uint64_t min_tail() const noexcept {
        std::uint64_t mint = consumers_[0].tail.load(std::memory_order_acquire);
        for (std::size_t i = 1; i < ConsumerCount; ++i)
            mint = std::min(mint, consumers_[i].tail.load(std::memory_order_acquire));
        return mint;
    }

  private: // types
    struct alignas(cache_line_size) ConsumerState {
        std::atomic<std::uint64_t> tail{0};
        std::size_t cached_head{0};
    };
    static_assert(sizeof(ConsumerState) == cache_line_size);

  private: // data members
    static constexpr std::size_t mask = Capacity - 1;

    alignas(cache_line_size) std::atomic<std::size_t> head_{0};
    std::size_t cached_tail_{0};

    std::array<ConsumerState, ConsumerCount> consumers_{};

    alignas(cache_line_size) std::array<T, Capacity> buffer_;
};

} // namespace lob