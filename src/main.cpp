#include <lob/books/dense_ladder_mirror.hpp>
#include <lob/books/dense_ladder_ob.hpp>
#include <lob/books/ob_snapshot.hpp>
#include <lob/command.hpp>
#include <lob/engine/engine.hpp>
#include <lob/input/replay_source.hpp>
#include <lob/tsc.hpp>

#include <cstdint>
#include <exception>
#include <filesystem>
#include <memory>
#include <print>
#include <vector>

namespace {

lob::NewOrder limit_order(std::uint64_t id, lob::Side side, std::int64_t price,
                          std::uint64_t quantity) {
    return lob::NewOrder{
        .id = lob::OrderId{id},
        .price = lob::Price{price},
        .quantity = lob::Quantity{quantity},
        .stp_id = lob::StpId{0},
        .side = side,
        .order_type = lob::OrderType::Limit,
        .time_in_force = lob::TimeInForce::Gtc,
        .self_trade_resolve = lob::SelfTradeResolve::CancelNew,
    };
}

lob::Command add(std::uint64_t t, std::uint64_t id, lob::Side side, std::int64_t price,
                 std::uint64_t quantity) {
    return {.t = lob::Timestamp{t},
            .type = lob::AddCommand{.order = limit_order(id, side, price, quantity)}};
}

lob::Command cancel(std::uint64_t t, std::uint64_t id) {
    return {.t = lob::Timestamp{t}, .type = lob::CancelCommand{.id = lob::OrderId{id}}};
}

lob::Command reduce(std::uint64_t t, std::uint64_t id, std::uint64_t by) {
    return {.t = lob::Timestamp{t},
            .type = lob::ReduceCommand{.id = lob::OrderId{id}, .quantity = lob::Quantity{by}}};
}

lob::Command end_session(std::uint64_t t) {
    return {.t = lob::Timestamp{t}, .type = lob::EndSessionCommand{}};
}

std::vector<lob::Command> sample_commands() {
    using lob::Side;
    return {
        add(1'000, 1, Side::Buy, 1000, 100), // rests
        add(2'000, 2, Side::Buy, 999, 50),   // rests
        add(3'000, 3, Side::Sell, 1002, 70), // rests
        add(4'000, 4, Side::Sell, 1000, 60), // trade 60 @ 1000 vs id 1 (id 1 left with 40)
        add(5'000, 5, Side::Sell, 999, 80),  // trades 40 @ 1000 vs id 1, then 40 @ 999 vs id 2
        cancel(6'000, 3),                    // cancels id 3
        reduce(7'000, 2, 5),                 // id 2: 10 -> 5
        add(8'000, 6, Side::Buy, 1005, 30),  // no asks left, so it rests
        cancel(9'000, 99),                   // unknown id: rejected
        end_session(10'000),                 // no GFD orders, nothing to purge
    };
}

} // namespace

int main() {

    using Book = lob::books::DenseLadderOrderBook<65536, lob::hashing::FibonacciHash>;
    using Mirror = lob::books::DenseLadderMirror<65536, lob::hashing::FibonacciHash>;
    using Source = lob::input::ReplaySource<lob::input::ReplayMode::MaximumThroughput>;
    using Engine = lob::engine::Engine<Book, Mirror, Source>;

    try {
        const double ticks_per_ns = lob::tsc_ticks_per_ns();

        std::vector<lob::Command> commands = sample_commands();
        lob::books::DenseLadderConfig book_config{.base = lob::Price{0}, .max_orders = 8192};

        Source input_source{std::move(commands), ticks_per_ns};

        std::filesystem::create_directories("out");

        auto engine = std::make_unique<Engine>(
            book_config, book_config, std::move(input_source), "out/trades.csv",
            lob::engine::ThreadCores{.input_core = 6, .book_core = 2, .mirror_core = 4});

        engine->start();
        engine->join_all();

        lob::books::BookSnapshot book_snapshot(book_config.max_orders);
        lob::books::BookSnapshot mirror_snapshot(book_config.max_orders);

        book_snapshot.get_snapshot(engine->get_book());
        mirror_snapshot.get_snapshot(engine->get_mirror());

        if (book_snapshot != mirror_snapshot) {
            std::println(stderr, "book and mirror don't match");
            return 2;
        }

    } catch (const std::exception &e) {
        std::println(stderr, "error: {}", e.what());
        return 1;
    }

    return 0;
}
