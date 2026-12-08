#pragma once

#include <lob/books/ob_concepts.hpp>
#include <lob/order_book_results.hpp>

namespace lob::books {

class BookSnapshot final {

  public:
    explicit BookSnapshot(std::size_t max_orders) : max_orders_(max_orders) {

        reset();
        bids_.resize(max_orders_);
        asks_.resize(max_orders_);
    }

    bool operator==(const BookSnapshot &) const = default;

    template <books::OrderBookViews Book> void get_snapshot(const Book &book) {
        reset();

        get_L2_snapshot<Book, Side::Buy>(book);
        get_L2_snapshot<Book, Side::Sell>(book);

        get_L3_snapshot<Book, Side::Buy>(book, bids_);
        get_L3_snapshot<Book, Side::Sell>(book, asks_);
    }

  private: // helpers
    void reset() {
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
    }

    template <books::OrderBookViews Book, Side S>
    void get_L3_snapshot(const Book &book, const std::vector<PriceLevel> &levels,
                         std::vector<OrderView> &orders) noexcept {
        // assuming l2 has already been acquired

        std::size_t count = 0;
        CopyResult result;

        for (PriceLevel pl : levels) {
            Price price = pl.price;
            std::vector<OrderView> temp(pl.order_count);
            if constexpr (S == Side::Buy)
                result = book.copy_orders_at_price(Side::Buy, price, temp);
            else
                result = book.copy_orders_at_price(Side::Sell, price, temp);

            std::copy(temp.begin(), temp.end(), orders.begin() + count);
            count += pl.order_count;
        }
    }

  private: // data members
    std::size_t max_orders_{};
    std::vector<PriceLevel> bid_levels_, ask_levels_;
    std::vector<OrderView> bids_, asks_;
};

} // namespace lob::books