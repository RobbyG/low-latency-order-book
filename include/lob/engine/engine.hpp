#pragma once

#include <lob/books/ob_concepts.hpp>
#include <lob/command.hpp>
#include <lob/event_writer.hpp>
#include <lob/input/source_concepts.hpp>
#include <lob/output/trade_csv_writer.hpp>
#include <lob/rings/spsc_ring.hpp>
#include <lob/rings_config.hpp>
#include <lob/thread_util.hpp>

#include <atomic>
#include <filesystem>
#include <latch>
#include <stdexcept>
#include <thread>
#include <utility>

namespace lob::engine {

enum class SpinPolicy { Pause, Busy };

inline constexpr int no_pin = -1;

struct ThreadCores {
    int input_core{no_pin};
    int book_core{no_pin};
    int mirror_core{no_pin};
    int output_core{no_pin};
};

using CommandRing = SpscRing<Command, command_ring_capacity>;

// The engine commands start, stop, join_all and the book/mirror getters must all be called from the
// same thread, including anything that chages state_; there is currently no mutex or otherwise
// control

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin = SpinPolicy::Busy>
class Engine final {

  public: // construction
    explicit Engine(Book::Config book_config, typename Mirror::Config mirror_config, Input input,
                    const std::filesystem::path &trades_csv_path, ThreadCores cores = {});

    // copy and move disabled
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;

    Engine(Engine &&) = delete;
    Engine &operator=(Engine &&) = delete;

    // engine manipulation API
    void start();
    void stop() noexcept;
    void join_all() noexcept;

    ~Engine() {
        stop();
    }

  public: // getters
    const Book &get_book() const {
        if (state_ != State::Finished)
            throw std::logic_error("book loop needs to be finished, call join_all() first");
        return book_;
    }

    const Mirror &get_mirror() const {
        if (state_ != State::Finished)
            throw std::logic_error("mirror loop needs to be finished, call join_all() first");
        return mirror_;
    }

  private: // constants and types
    enum class State { Created, Running, Finished };

  private: // thread loops
    void input_loop(std::stop_token st) noexcept;
    void book_loop() noexcept;
    void mirror_loop() noexcept;
    void output_loop() noexcept;

  private: // helpers
    static void idle() noexcept {
        if constexpr (Spin == SpinPolicy::Pause)
            pause_cpu();
    }

  private:
    State state_{State::Created};

    std::latch threads_ready_{3}; // book, mirror and output threads
    ThreadCores cores_{};

    // rings
    CommandRing command_ring_;
    EventRing event_ring_;

    // input thread data
    alignas(cache_line_size) Input input_;

    // book thread data
    alignas(cache_line_size) EventWriter event_writer_;
    Book book_;

    // mirror thread data
    alignas(cache_line_size) Mirror mirror_;

    // output thread data
    alignas(cache_line_size) output::TradeCsvWriter output_;

    // thread stoppers
    alignas(cache_line_size) std::atomic<bool> input_done_{false};
    std::atomic<bool> book_done_{false};

    // threads
    std::jthread input_thread_;
    std::jthread book_thread_;
    std::jthread mirror_thread_;
    std::jthread output_thread_;
};

} // namespace lob::engine

#include <lob/engine/detail/engine_impl.hpp>