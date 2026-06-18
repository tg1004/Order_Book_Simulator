#include "order_book.h"

#include <algorithm>
#include <chrono>
#include <limits>

namespace {

constexpr int64_t kMarketBuyPrice = std::numeric_limits<int64_t>::max();
constexpr int64_t kMarketSellPrice = 0;

uint64_t now_ns() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

}  // namespace

OrderBook::OrderBook(const std::string& symbol) : symbol_(symbol) {
    order_map_.reserve(kInitialOrderCapacity);
    order_map_.max_load_factor(0.7f);
    trade_log_.reserve(kInitialTradeCapacity);
}

bool OrderBook::validate_order(const Order& order) const {
    if (order.quantity == 0) {
        return false;
    }
    if (order.type != Type::MARKET && order.price < 0) {
        return false;
    }
    return true;
}

uint64_t OrderBook::available_liquidity(const Order& order) const {
    uint64_t available = 0;
    if (order.side == Side::BUY) {
        for (const auto& [price, level] : asks_) {
            if (order.type == Type::MARKET || order.price >= price) {
                available += level.total_qty;
            }
        }
    } else {
        for (const auto& [price, level] : bids_) {
            if (order.type == Type::MARKET || order.price <= price) {
                available += level.total_qty;
            }
        }
    }
    return available;
}

void OrderBook::record_trade(std::vector<Trade>& session_trades, const Order& incoming,
                             const Order& resting, uint32_t fill_qty,
                             uint64_t timestamp_ns) {
    const uint64_t trade_id = next_trade_id_++;
    const uint64_t buy_id =
        incoming.side == Side::BUY ? incoming.order_id : resting.order_id;
    const uint64_t sell_id =
        incoming.side == Side::BUY ? resting.order_id : incoming.order_id;

    trade_log_.emplace_back(
        Trade{trade_id, buy_id, sell_id, symbol_, resting.price, fill_qty, timestamp_ns});
    session_trades.push_back(trade_log_.back());
}

void OrderBook::remove_resting_order(PriceLevel& level, std::list<Order>::iterator it) {
    order_map_.erase(it->order_id);
    level.orders.erase(it);
}

void OrderBook::rollback_trades(const std::vector<Trade>& trades,
                                std::vector<Trade>& session_trades, Order& incoming) {
    for (auto it = trades.rbegin(); it != trades.rend(); ++it) {
        const Trade& trade = *it;
        auto log_it = std::find_if(trade_log_.rbegin(), trade_log_.rend(),
                                   [&](const Trade& logged) {
                                       return logged.trade_id == trade.trade_id;
                                   });
        if (log_it == trade_log_.rend()) {
            continue;
        }

        const uint64_t resting_id =
            incoming.side == Side::BUY ? trade.sell_order_id : trade.buy_order_id;
        const bool incoming_is_buy = incoming.side == Side::BUY;
        const Side resting_side = incoming_is_buy ? Side::SELL : Side::BUY;
        const int64_t resting_price = trade.price;

        Order restored;
        restored.order_id = resting_id;
        restored.symbol = symbol_;
        restored.side = resting_side;
        restored.type = Type::LIMIT;
        restored.price = resting_price;
        restored.quantity = trade.quantity;
        restored.filled_qty = 0;
        restored.timestamp_ns = trade.timestamp_ns;
        restored.status = Status::PENDING;

        if (resting_side == Side::BUY) {
            auto& level = bids_[resting_price];
            level.price = resting_price;
            level.orders.push_back(restored);
            level.total_qty += trade.quantity;
            auto list_it = std::prev(level.orders.end());
            order_map_[resting_id] = {Side::BUY, resting_price, list_it};
        } else {
            auto& level = asks_[resting_price];
            level.price = resting_price;
            level.orders.push_back(restored);
            level.total_qty += trade.quantity;
            auto list_it = std::prev(level.orders.end());
            order_map_[resting_id] = {Side::SELL, resting_price, list_it};
        }

        trade_log_.erase(std::next(log_it).base());
    }

    incoming.filled_qty = 0;
    incoming.status = Status::CANCELLED;
    session_trades.clear();
}

void OrderBook::rest_order(Order& order, uint32_t remaining_qty) {
    if (remaining_qty == 0) {
        order.status = order.filled_qty > 0 ? Status::PARTIAL : Status::FILLED;
        if (order.filled_qty == order.quantity) {
            order.status = Status::FILLED;
        }
        return;
    }

    if (order_map_.find(order.order_id) != order_map_.end()) {
        return;
    }

    order.quantity = remaining_qty + order.filled_qty;
    order.status = order.filled_qty > 0 ? Status::PARTIAL : Status::PENDING;

    const uint64_t order_id = order.order_id;
    const int64_t price = order.price;

    if (order.side == Side::BUY) {
        auto& level = bids_[price];
        level.price = price;
        level.orders.emplace_back(std::move(order));
        level.total_qty += remaining_qty;
        auto it = std::prev(level.orders.end());
        order_map_.emplace(order_id, OrderLocation{Side::BUY, price, it});
    } else {
        auto& level = asks_[price];
        level.price = price;
        level.orders.emplace_back(std::move(order));
        level.total_qty += remaining_qty;
        auto it = std::prev(level.orders.end());
        order_map_.emplace(order_id, OrderLocation{Side::SELL, price, it});
    }
}

std::vector<Trade> OrderBook::add_order(Order& order) {
    if (!validate_order(order)) {
        return {};
    }

    if (order.type == Type::MARKET) {
        order.price = order.side == Side::BUY ? kMarketBuyPrice : kMarketSellPrice;
    }

    if (order.type == Type::FOK && available_liquidity(order) < order.quantity) {
        order.status = Status::CANCELLED;
        return {};
    }

    std::vector<Trade> session_trades;
    session_trades.reserve(4);
    uint32_t remaining_qty = order.quantity;
    const uint64_t timestamp_ns =
        order.timestamp_ns != 0 ? order.timestamp_ns : now_ns();
    order.timestamp_ns = timestamp_ns;

    while (remaining_qty > 0) {
        if (order.side == Side::BUY) {
            if (asks_.empty()) {
                break;
            }
            auto ask_it = asks_.begin();
            const int64_t best_ask_price = ask_it->first;
            if (order.price < best_ask_price) {
                break;
            }

            PriceLevel& level = ask_it->second;
            while (remaining_qty > 0 && !level.orders.empty()) {
                auto resting_it = level.orders.begin();
                Order& resting = *resting_it;
                const uint32_t resting_remaining = resting.quantity - resting.filled_qty;
                const uint32_t fill_qty = std::min(remaining_qty, resting_remaining);

                record_trade(session_trades, order, resting, fill_qty, timestamp_ns);

                remaining_qty -= fill_qty;
                order.filled_qty += fill_qty;
                resting.filled_qty += fill_qty;
                level.total_qty -= fill_qty;

                if (resting.filled_qty == resting.quantity) {
                    resting.status = Status::FILLED;
                    remove_resting_order(level, resting_it);
                } else {
                    resting.status = Status::PARTIAL;
                }
            }

            if (level.orders.empty()) {
                asks_.erase(best_ask_price);
            }
        } else {
            if (bids_.empty()) {
                break;
            }
            auto bid_it = bids_.begin();
            const int64_t best_bid_price = bid_it->first;
            if (order.price > best_bid_price) {
                break;
            }

            PriceLevel& level = bid_it->second;
            while (remaining_qty > 0 && !level.orders.empty()) {
                auto resting_it = level.orders.begin();
                Order& resting = *resting_it;
                const uint32_t resting_remaining = resting.quantity - resting.filled_qty;
                const uint32_t fill_qty = std::min(remaining_qty, resting_remaining);

                record_trade(session_trades, order, resting, fill_qty, timestamp_ns);

                remaining_qty -= fill_qty;
                order.filled_qty += fill_qty;
                resting.filled_qty += fill_qty;
                level.total_qty -= fill_qty;

                if (resting.filled_qty == resting.quantity) {
                    resting.status = Status::FILLED;
                    remove_resting_order(level, resting_it);
                } else {
                    resting.status = Status::PARTIAL;
                }
            }

            if (level.orders.empty()) {
                bids_.erase(best_bid_price);
            }
        }
    }

    if (order.type == Type::FOK && remaining_qty > 0) {
        rollback_trades(session_trades, session_trades, order);
        return {};
    }

    if (remaining_qty > 0) {
        if (order.type == Type::LIMIT) {
            rest_order(order, remaining_qty);
        } else if (order.type == Type::IOC || order.type == Type::MARKET) {
            order.status =
                order.filled_qty > 0 ? (remaining_qty > 0 ? Status::PARTIAL : Status::FILLED)
                                     : Status::CANCELLED;
            if (order.filled_qty == order.quantity) {
                order.status = Status::FILLED;
            }
        }
    } else {
        order.status = Status::FILLED;
    }

    return session_trades;
}

bool OrderBook::cancel_order(uint64_t order_id) {
    auto loc_it = order_map_.find(order_id);
    if (loc_it == order_map_.end()) {
        return false;
    }

    const OrderLocation loc = loc_it->second;
    if (loc.side == Side::BUY) {
        auto book_it = bids_.find(loc.price);
        if (book_it == bids_.end()) {
            return false;
        }
        PriceLevel& level = book_it->second;
        const uint32_t remaining = loc.it->quantity - loc.it->filled_qty;
        level.total_qty -= remaining;
        loc.it->status = Status::CANCELLED;
        remove_resting_order(level, loc.it);
        if (level.orders.empty()) {
            bids_.erase(loc.price);
        }
    } else {
        auto book_it = asks_.find(loc.price);
        if (book_it == asks_.end()) {
            return false;
        }
        PriceLevel& level = book_it->second;
        const uint32_t remaining = loc.it->quantity - loc.it->filled_qty;
        level.total_qty -= remaining;
        loc.it->status = Status::CANCELLED;
        remove_resting_order(level, loc.it);
        if (level.orders.empty()) {
            asks_.erase(loc.price);
        }
    }

    return true;
}

bool OrderBook::modify_order(uint64_t order_id, int64_t new_price, uint32_t new_qty) {
    auto loc_it = order_map_.find(order_id);
    if (loc_it == order_map_.end()) {
        return false;
    }
    if (new_qty == 0 || new_price < 0) {
        return false;
    }

    Order modified = *loc_it->second.it;
    modified.price = new_price;
    modified.quantity = new_qty;
    modified.filled_qty = 0;
    modified.status = Status::PENDING;
    modified.type = Type::LIMIT;

    if (!cancel_order(order_id)) {
        return false;
    }

    add_order(modified);
    return true;
}

int64_t OrderBook::best_bid() const {
    return bids_.empty() ? 0 : bids_.begin()->first;
}

int64_t OrderBook::best_ask() const {
    return asks_.empty() ? 0 : asks_.begin()->first;
}

int64_t OrderBook::spread() const {
    if (bids_.empty() || asks_.empty()) {
        return 0;
    }
    return best_ask() - best_bid();
}

int64_t OrderBook::mid_price() const {
    if (bids_.empty() || asks_.empty()) {
        return 0;
    }
    return (best_ask() + best_bid()) / 2;
}

uint64_t OrderBook::total_bid_qty() const {
    uint64_t total = 0;
    for (const auto& [price, level] : bids_) {
        (void)price;
        total += level.total_qty;
    }
    return total;
}

uint64_t OrderBook::total_ask_qty() const {
    uint64_t total = 0;
    for (const auto& [price, level] : asks_) {
        (void)price;
        total += level.total_qty;
    }
    return total;
}

double OrderBook::order_book_imbalance() const {
    const uint64_t bid_qty = total_bid_qty();
    const uint64_t ask_qty = total_ask_qty();
    const uint64_t sum = bid_qty + ask_qty;
    if (sum == 0) {
        return 0.0;
    }
    return static_cast<double>(static_cast<int64_t>(bid_qty) - static_cast<int64_t>(ask_qty)) /
           static_cast<double>(sum);
}

std::vector<OrderBook::DepthLevel> OrderBook::get_bid_depth(int levels) const {
    std::vector<DepthLevel> depth;
    depth.reserve(static_cast<size_t>(levels));
    for (const auto& [price, level] : bids_) {
        if (static_cast<int>(depth.size()) >= levels) {
            break;
        }
        depth.push_back({price, level.total_qty});
    }
    return depth;
}

std::vector<OrderBook::DepthLevel> OrderBook::get_ask_depth(int levels) const {
    std::vector<DepthLevel> depth;
    depth.reserve(static_cast<size_t>(levels));
    for (const auto& [price, level] : asks_) {
        if (static_cast<int>(depth.size()) >= levels) {
            break;
        }
        depth.push_back({price, level.total_qty});
    }
    return depth;
}

bool OrderBook::is_empty() const {
    return bids_.empty() && asks_.empty();
}

size_t OrderBook::order_count() const {
    return order_map_.size();
}

bool OrderBook::check_invariants() const {
    if (!bids_.empty() && !asks_.empty()) {
        if (bids_.begin()->first >= asks_.begin()->first) {
            return false;
        }
    }

    size_t actual_count = 0;
    for (const auto& [price, level] : bids_) {
        (void)price;
        if (level.total_qty == 0) {
            return false;
        }
        for (const auto& resting : level.orders) {
            if (resting.filled_qty > resting.quantity) {
                return false;
            }
            actual_count++;
        }
    }
    for (const auto& [price, level] : asks_) {
        (void)price;
        if (level.total_qty == 0) {
            return false;
        }
        for (const auto& resting : level.orders) {
            if (resting.filled_qty > resting.quantity) {
                return false;
            }
            actual_count++;
        }
    }

    if (order_map_.size() != actual_count) {
        return false;
    }

    return true;
}

double OrderBook::calculate_vwap(uint64_t window_seconds) const {
    if (trade_log_.empty()) {
        return 0.0;
    }

    const uint64_t latest_ts = trade_log_.back().timestamp_ns;
    const uint64_t window_ns = window_seconds * 1'000'000'000ULL;
    const uint64_t cutoff =
        latest_ts > window_ns ? latest_ts - window_ns : 0;

    long double value = 0.0;
    uint64_t volume = 0;
    for (const auto& trade : trade_log_) {
        if (trade.timestamp_ns < cutoff) {
            continue;
        }
        value += static_cast<long double>(trade.price) * trade.quantity;
        volume += trade.quantity;
    }

    if (volume == 0) {
        return 0.0;
    }
    return static_cast<double>(value / volume);
}

const std::vector<Trade>& OrderBook::get_trades() const {
    return trade_log_;
}

const std::string& OrderBook::symbol() const {
    return symbol_;
}
