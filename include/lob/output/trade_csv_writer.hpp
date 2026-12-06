#pragma once

#include <lob/market_event.hpp>

#include <array>
#include <cassert>
#include <charconv>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <system_error>

namespace lob::output {

class TradeCsvWriter final {

  public:
    explicit TradeCsvWriter(const std::filesystem::path &path);
    ~TradeCsvWriter();

    // copy and move disabled
    TradeCsvWriter(const TradeCsvWriter &) = delete;
    TradeCsvWriter &operator=(const TradeCsvWriter &) = delete;

    TradeCsvWriter(TradeCsvWriter &&) = delete;
    TradeCsvWriter &operator=(TradeCsvWriter &&) = delete;

    void write_trade(const MarketEvent &event) noexcept;
    void flush() noexcept;

    std::uint64_t failed_writes() const noexcept {
        return failed_writes_;
    }

  private: // constants and types
    static constexpr std::size_t buffer_size = 64 * 1024;
    static constexpr std::size_t max_line_size = 256;
    static_assert(buffer_size > max_line_size, "the buffer must be bigger than a single line");

    struct FileCloser {
        void operator()(std::FILE *f) const noexcept {
            std::fclose(f);
        }
    };

  private: // helpers
    template <std::integral T> void append(char *&pos, T value) noexcept {
        const auto [ptr, ec] = std::to_chars(pos, buffer_.data() + buffer_.size(), value);
        assert(ec == std::errc{} && "the max_line_size reserve guarantees room");
        pos = ptr;
    }

  private: // data members
    std::unique_ptr<std::FILE, FileCloser> file_;
    std::array<char, buffer_size> buffer_;
    std::size_t used_{0};
    std::uint64_t failed_writes_{0};
};

} // namespace lob::output