#pragma once

#include <lob/command.hpp>
#include <lob/tsc.hpp>

namespace lob {
namespace input {

enum class ReplayMode { MaximumThroughput, Timestamped };

template <ReplayMode Mode> class ReplaySource {

  public: // constants and types
  public: // construction
    ReplaySource(std::vector<Command> commands)
        : commands_(std::move(commands), ticks_per_ns_(tsc_ticks_per_ns())) {
        if constexpr (Mode == ReplayMode::Timestamped) {
            tsc_ticks_.reserve(commands.size());
            for (const Command &command : commands_)
                tsc_ticks_.push_back(static_cast<std::uint64_t>(double(command.t) * ticks_per_ns));
        }
    }

    // copy and move disabled

    ReplaySource(const ReplaySource &) = delete;
    ReplaySource &operator=(const ReplaySource &) = delete;

    ReplaySource(ReplaySource &&) = default;
    ReplaySource &operator=(ReplaySource &&) = default;

    // control API
    void start() noexcept {
        if constexpr (Mode == ReplayMode::Timestamped)
            start_ = read_tsc();
    }

    bool poll(Command &command) noexcept {
        if (next_ == commands_.size()) {
            finished_ = true;
            return false;
        }

        if constexpr (Mode == ReplayMode::Timestamped) {
            assert(start_ != 0 && "we have to start() first before poll()");
            if (read_tsc() - start_ < tsc_ticks_[next_])
                return false;
        }
        command = commands_[next_++];
        return true;
    }

    bool finished() const noexcept {
        return finished_;
    }

  private: // data members
    std::vector<Command> commands_;
    double ticks_per_ns_;
    std::vector<std::uint64_t> tsc_ticks_;
    std::size_t next_{0};
    bool finished_{false};
};

} // namespace input
} // namespace lob
