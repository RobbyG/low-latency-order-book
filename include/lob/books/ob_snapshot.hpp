#pragma once

#include <lob/books/ob_concepts.hpp>
#include <lob/order_book_results.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <span>
#include <vector>

namespace lob::books {

class BookSnapshot final {

  public:
    explicit BookSnapshot(std::size_t max_orders) : max_orders_(max_orders) {

        resize();
        bids_.resize(max_orders_);
        asks_.resize(max_orders_);
    }

    bool operator==(const BookSnapshot &other) const {
        return bid_levels_ == other.bid_levels_ && ask_levels_ == other.ask_levels_ &&
               std::ranges::equal(std::span{bids_}.first(bids_count_),
                                  std::span{other.bids_}.first(other.bids_count_)) &&
               std::ranges::equal(std::span{asks_}.first(asks_count_),
                                  std::span{other.asks_}.first(other.asks_count_));
    }

    template <books::OrderBookViews Book> void get_snapshot(const Book &book) {
        resize();

        get_L2_snapshot<Book, Side::Buy>(book);
        get_L2_snapshot<Book, Side::Sell>(book);

        get_L3_snapshot<Book, Side::Buy>(book, bid_levels_, bids_, bids_count_);
        get_L3_snapshot<Book, Side::Sell>(book, ask_levels_, asks_, asks_count_);
    }

  private: // helpers
    void resize() {
        bid_levels_.resize(max_orders_);
        ask_levels_.resize(max_orders_);
    }

    template <books::OrderBookViews Book, Side S> void get_L2_snapshot(const Book &book) noexcept {
        CopyResult result;
        if constexpr (S == Side::Buy) {
            result = book.copy_bid_depth(bid_levels_);
            bid_levels_.resize(result.written);
        } else {
            result = book.copy_ask_depth(ask_levels_);
            ask_levels_.resize(result.written);
        }
        assert(result.written == result.available && "we must get all available levels");
    }

    template <books::OrderBookViews Book, Side S>
    void get_L3_snapshot(const Book &book, const std::vector<PriceLevel> &levels,
                         std::vector<OrderView> &orders, std::size_t &count) {
        // assuming L2 has already been acquired
        const std::span<OrderView> out{orders};

        count = 0;
        for (const PriceLevel &pl : levels) {
            const CopyResult result = book.copy_orders_at_price(S, pl.price, out.subspan(count));

            assert(result.written == result.available && "we must get all available orders");
            assert(result.written == pl.order_count);

            count += result.written;
        }
    }

  private: // data members
    std::size_t max_orders_{};
    std::vector<PriceLevel> bid_levels_, ask_levels_;
    std::vector<OrderView> bids_, asks_;
    std::size_t bids_count_{}, asks_count_{};
};

} // namespace lob::books