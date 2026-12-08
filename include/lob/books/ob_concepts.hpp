#pragma once

#include <lob/domain_types.hpp>
#include <lob/event_writer.hpp>
#include <lob/order.hpp>
#include <lob/order_book_results.hpp>

#include <concepts>
#include <cstdint>
#include <span>

namespace lob::books {

template <typename Book>
concept OrderBookConstructible =
    requires { typename Book::Config; } && std::constructible_from<Book, typename Book::Config> &&
    requires(const typename Book::Config &config) {
        { config.max_orders } -> std::convertible_to<std::uint32_t>;
    };

template <typename Book>
concept OrderBookCommands = requires(Book &book, const NewOrder &order, OrderId id,
                                     Quantity quantity, EventWriter &event_writer) {
    { book.add_order(order, event_writer) } noexcept -> std::same_as<AddResult>;
    { book.cancel_order(id, event_writer) } noexcept -> std::same_as<CancelResult>;
    { book.reduce_order_by(id, quantity, event_writer) } noexcept -> std::same_as<ReduceResult>;
    { book.replace_order(id, order, event_writer) } noexcept -> std::same_as<ReplaceResult>;
    { book.end_session(event_writer) } noexcept -> std::same_as<void>;

    { book.reset() } noexcept -> std::same_as<void>;
};

template <typename Book>
concept OrderBookL1View =
    requires(const Book &const_book, PriceQuantity &price_quantity, Side side) {
        { const_book.best_bid(price_quantity) } noexcept -> std::same_as<bool>;
        { const_book.best_ask(price_quantity) } noexcept -> std::same_as<bool>;
        { const_book.best_price_quantity(side, price_quantity) } noexcept -> std::same_as<bool>;
    };

template <typename Book>
concept OrderBookL2View =
    requires(const Book &const_book, Side side, std::span<PriceLevel> price_levels) {
        { const_book.copy_bid_depth(price_levels) } noexcept -> std::same_as<CopyResult>;
        { const_book.copy_ask_depth(price_levels) } noexcept -> std::same_as<CopyResult>;
    };

template <typename Book>
concept OrderBookL3View = requires(const Book &const_book, OrderId id, Side side, Price price,
                                   OrderView &order_view, std::span<OrderView> order_views) {
    { const_book.find_order(id, order_view) } noexcept -> std::same_as<bool>;

    { const_book.copy_best_bid_orders(order_views) } noexcept -> std::same_as<CopyResult>;
    { const_book.copy_best_ask_orders(order_views) } noexcept -> std::same_as<CopyResult>;
    {
        const_book.copy_orders_at_price(side, price, order_views)
    } noexcept -> std::same_as<CopyResult>;
};

template <typename Mirror>
concept MirrorConcept = requires(Mirror &mirror, const MarketEvent &event) {
    { mirror.apply_event(event) } noexcept -> std::same_as<void>;
};

template <typename Book>
concept OrderBookSkeleton = OrderBookConstructible<Book> && OrderBookCommands<Book>;

template <typename Book>
concept OrderBookImpl = OrderBookConstructible<Book> && OrderBookCommands<Book> &&
                        OrderBookL1View<Book> && OrderBookL2View<Book> && OrderBookL3View<Book>;

template <typename Book>
concept OrderBookViews = OrderBookConstructible<Book> && OrderBookL1View<Book> &&
                         OrderBookL2View<Book> && OrderBookL3View<Book>;

template <typename Mirror>
concept OrderBookMirror =
    OrderBookConstructible<Mirror> && OrderBookL1View<Mirror> && OrderBookL2View<Mirror> &&
    OrderBookL3View<Mirror> && MirrorConcept<Mirror>;
} // namespace lob::books