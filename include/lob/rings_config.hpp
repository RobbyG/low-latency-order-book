#pragma once

#include <cstddef>

namespace lob {

// capacity = slots in ring buffer, must be power of 2
// size of event ring larger than command ring because there can be multiple trades per command
// can be adjusted later if needed

inline constexpr std::size_t command_ring_capacity = 1 << 15; // 32768 - 1 commands
static_assert((command_ring_capacity & (command_ring_capacity - 1)) == 0,
              "command_ring_capacity must be a power of 2");

inline constexpr std::size_t event_ring_capacity = 1 << 17; // 131072 - 1 trades
static_assert((event_ring_capacity & (event_ring_capacity - 1)) == 0,
              "event_ring_capacity must be a power of 2");

inline constexpr std::size_t event_ring_consumer_count = 2; // mirror + output

inline constexpr std::size_t mirror_consumer_id = 0;
inline constexpr std::size_t output_consumer_id = 1;

} // namespace lob