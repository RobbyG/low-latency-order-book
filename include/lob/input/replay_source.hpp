#pragma once

#include <lob/command.hpp>
#include <lob/tsc.hpp>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <utility>
#include <vector>

namespace lob {
namespace input {

enum class ReplayMode { MaximumThroughput, Timestamped };

template <ReplayMode Mode> class ReplaySource {

  public: // constants and types
  public: // construction
    ReplaySource(std::vector<Command> commands, double ticks_per_ns)
        : commands_(std::move(commands)) {
        if constexpr (Mode == ReplayMode::Timestamped) {

            if (commands_.empty())
                return;

            tsc_ticks_.reserve(commands_.size());

            const Timestamp first_t = commands_.front().t;
            Timestamp latest_t = first_t;

            for (const Command &comm : commands_) {
                latest_t = std::max(latest_t, comm.t);
                tsc_ticks_.push_back(static_cast<std::uint64_t>(
                    double((latest_t - first_t).get_value()) * ticks_per_ns));
            }
        }
    }

    // copy disabled
    ReplaySource(const ReplaySource &) = delete;
    ReplaySource &operator=(const ReplaySource &) = delete;

    ReplaySource(ReplaySource &&) = default;
    ReplaySource &operator=(ReplaySource &&) = default;

    // control API
    void start() noexcept {
        if constexpr (Mode == ReplayMode::Timestamped)
            start_ = read_tsc();
    }

    bool poll(Command &comm) noexcept {
        if (next_ == commands_.size()) {
            finished_ = true;
            return false;
        }

        if constexpr (Mode == ReplayMode::Timestamped) {
            assert(start_ != 0 && "we have to start() first before poll()");
            if (read_tsc() - start_ < tsc_ticks_[next_])
                return false;
        }
        comm = commands_[next_++];
        return true;
    }

    bool finished() const noexcept {
        return finished_;
    }

  private: // data members
    std::vector<Command> commands_;
    std::vector<std::uint64_t> tsc_ticks_;
    std::uint64_t start_{0};
    std::size_t next_{0};
    bool finished_{false};
};

} // namespace input
} // namespace lob
