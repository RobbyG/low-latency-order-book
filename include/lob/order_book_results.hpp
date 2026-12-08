#pragma once

#include <lob/domain_types.hpp>
#include <lob/order.hpp>

#include <cstdint>
#include <utility>

namespace lob {

enum class RejectReason : std::uint8_t {
    InvalidQuantity,
    InvalidPrice,
    DuplicateOrderId,
    UnknownOrderId,
    FokNotFillable,
    ExceedsRestingQuantity,
    SideChangeNotAllowed,
};

enum class MatchOutcome : std::uint8_t {
    None,
    Aborted,
    Filled,
    Exhausted,
};

enum class AddStatus : std::uint8_t {
    Accepted,
    Rested,
    RemainderCancelled,

    DuplicateOrderId,
    BookFull,
    WouldNotFullyFill,

    NotAttempted,
};

struct AddResult {
    Quantity remaining{};
    Quantity stp_decremented{};
    AddStatus status{AddStatus::NotAttempted};
    MatchOutcome outcome{MatchOutcome::None};

    [[nodiscard]] bool accepted() const noexcept {
        return status == AddStatus::Accepted;
    }

    [[nodiscard]] bool rejected() const noexcept {
        return !accepted();
    }
};

static_assert(sizeof(AddResult) <= 24, "AddResult size must be <= 24 bytes");

enum class CancelStatus : std::uint8_t {
    Cancelled,
    NotFound,

    NotAttempted,
};

struct CancelResult {
    Quantity quantity{};
    CancelStatus status{CancelStatus::NotAttempted};

    [[nodiscard]] bool cancelled() const noexcept {
        return status == CancelStatus::Cancelled;
    }
};
static_assert(sizeof(CancelResult) <= 16, "CancelResult size must be <= 16 bytes");

enum class ReduceStatus : std::uint8_t {
    Reduced,
    Cancelled,
    NotFound,
    ExceedsRestingQuantity,
    NotAttempted,
};

struct ReduceResult {
    Quantity new_quantity{};
    Quantity old_quantity{};

    ReduceStatus status{ReduceStatus::NotAttempted};

    [[nodiscard]] bool changed() const noexcept {
        return status == ReduceStatus::Reduced || status == ReduceStatus::Cancelled;
    }
};
static_assert(sizeof(ReduceResult) <= 24, "ReduceResult size must be <= 24 bytes");

struct ReplaceResult {

    Quantity new_quantity{};
    CancelStatus cancel_status{CancelStatus::NotAttempted};
    AddStatus add_status{AddStatus::NotAttempted};
    MatchOutcome outcome{MatchOutcome::None};

    [[nodiscard]] bool replaced() const noexcept {
        return cancel_status == CancelStatus::Cancelled && add_status == AddStatus::Accepted;
    }

    [[nodiscard]] bool rested() const noexcept {
        return replaced() && new_quantity != Quantity{0};
    }
};

static_assert(sizeof(ReplaceResult) == 16, "ReplaceResult size must be 16 bytes");

struct CopyResult {
    std::uint32_t written{};
    std::uint32_t available{};

    [[nodiscard]] bool truncated() const noexcept {
        return written < available;
    }
};

// L1 view

struct PriceQuantity {
    Price price{};
    Quantity quantity{};
};
static_assert(sizeof(PriceQuantity) == 16, "PriceQuantity size must be 16 bytes");

// L2 view
struct PriceLevel {

    bool operator==(const PriceLevel &) const = default;

    Price price{};
    Quantity total_quantity{};
    std::uint32_t order_count{};
    Side side{};
};
static_assert(sizeof(PriceLevel) == 24, "PriceLevel size must be 24 bytes");

// L3 view
struct OrderView {

    bool operator==(const OrderView &) const = default;

    OrderId id{};
    Price price{};
    Quantity quantity{};
    StpId stp_id{};
    Side side{};
    TimeInForce time_in_force{};
};
static_assert(sizeof(OrderView) == 32, "OrderView size must be 32 bytes");

} // namespace lob