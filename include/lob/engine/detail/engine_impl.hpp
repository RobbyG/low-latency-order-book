// Included by <lob/engine/engine.hpp>. Do not include directly.

#pragma once

#include <lob/books/ob_concepts.hpp>
#include <lob/command.hpp>
#include <lob/engine/engine.hpp>
#include <lob/event_writer.hpp>
#include <lob/input/replay_source.hpp>
#include <lob/input/source_concepts.hpp>
#include <lob/instrument.hpp>
#include <lob/overloaded.hpp>
#include <lob/rings/spmc_broadcast_ring.hpp>
#include <lob/rings/spsc_ring.hpp>
#include <lob/thread_util.hpp>

namespace lob::engine {

// construction

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
Engine<Book, Mirror, Input, Spin>::Engine(Book::Config book_config,
                                          typename Mirror::Config mirror_config, Input input,
                                          const std::filesystem::path &trade_csv_path,
                                          ThreadCores cores)
    : cores_(cores), command_ring_(), event_ring_(), input_(std::move(input)),
      event_writer_(event_ring_), book_(book_config), mirror_(mirror_config),
      output_(trade_csv_path) {
    if (mirror_config.max_orders < book_config.max_orders)
        throw std::invalid_argument(
            "mirror must be able to hold at least as many orders as the book");
    state_ = State::Created;
}

// engine manipulation API

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::start() {
    if (state_ != State::Created)
        throw std::logic_error("Engine::start() can only be called once");

    try {
        output_thread_ = std::jthread([this]() { output_loop(); });
        mirror_thread_ = std::jthread([this]() { mirror_loop(); });
        book_thread_ = std::jthread([this]() { book_loop(); });
        input_thread_ = std::jthread([this](std::stop_token st) { input_loop(st); });
    } catch (...) {
        input_done_.store(true, std::memory_order_release);

        if (!book_thread_.joinable())
            book_done_.store(true, std::memory_order_release);
        join_all();
        throw;
    }
}

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::stop() noexcept {
    input_thread_.request_stop();
    join_all();
}

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::join_all() noexcept {
    if (input_thread_.joinable())
        input_thread_.join();
    if (book_thread_.joinable())
        book_thread_.join();
    if (mirror_thread_.joinable())
        mirror_thread_.join();
    if (output_thread_.joinable())
        output_thread_.join();

    state_ = State::Finished;
}

// thread loops

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::input_loop(std::stop_token st) noexcept {
    if (cores_.input_core != no_pin)
        pin_to_core_or_die(cores_.input_core);
    threads_ready_.wait();
    input_.start();
    while (!st.stop_requested() && !input_.finished()) {

        Command command;
        if (!input_.poll(command)) {
            idle();
            continue;
        }
        // TODO command content validation
        while (!command_ring_.push(command))
            idle();
    }

    input_done_.store(true, std::memory_order_release);
}

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::book_loop() noexcept {
    if (cores_.book_core != no_pin)
        pin_to_core_or_die(cores_.book_core);
    threads_ready_.count_down();

    Command command;
    while (true) {
        if (!command_ring_.pop(command)) {
            if (!input_done_.load(std::memory_order_acquire)) {
                idle();
                continue;
            }
            if (!command_ring_.pop(command))
                break;
        }

        // TODO (maybe) deal with return values from book commands
        event_writer_.set_command_timestamp(command.t);
        std::visit(
            Overloaded{
                [&](const AddCommand &c) { (void)book_.add_order(c.order, event_writer_); },
                [&](const CancelCommand &c) { (void)book_.cancel_order(c.id, event_writer_); },
                [&](const ReduceCommand &c) {
                    (void)book_.reduce_order_by(c.id, c.quantity, event_writer_);
                },
                [&](const ReplaceCommand &c) {
                    (void)book_.replace_order(c.id, c.order, event_writer_);
                },
                [&](const EndSessionCommand &) { book_.end_session(event_writer_); },
            },
            command.type);
    }

    book_done_.store(true, std::memory_order_release);
}

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::mirror_loop() noexcept {
    if (cores_.mirror_core != no_pin)
        pin_to_core_or_die(cores_.mirror_core);
    threads_ready_.count_down();

    MarketEvent event;
    while (true) {
        if (!event_ring_.pop<mirror_consumer_id>(event)) {
            if (!book_done_.load(std::memory_order_acquire)) {
                idle();
                continue;
            }
            if (!event_ring_.pop<mirror_consumer_id>(event))
                break;
        }

        mirror_.apply_event(event);
    }
}

template <books::OrderBookSkeleton Book, books::OrderBookMirror Mirror, input::InputSource Input,
          SpinPolicy Spin>
void Engine<Book, Mirror, Input, Spin>::output_loop() noexcept {
    if (cores_.output_core != no_pin)
        pin_to_core_or_die(cores_.output_core);
    threads_ready_.count_down();

    MarketEvent event;
    while (true) {
        if (!event_ring_.pop<output_consumer_id>(event)) {
            if (!book_done_.load(std::memory_order_acquire)) {
                idle();
                continue;
            }
            if (!event_ring_.pop<output_consumer_id>(event))
                break;
        }

        output_.write_trade(event);
    }
    output_.flush();
}

} // namespace lob::engine