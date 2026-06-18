#pragma once

#include <cstdint>
#include <functional>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "order.h"
#include "price_level.h"
#include "trade.h"

class OrderBook {
public:
    struct DepthLevel {
        int64_t price = 0;
        uint64_t qty = 0;
    };

    explicit OrderBook(const std::string& symbol);

    std::vector<Trade> add_order(Order& order);
    bool cancel_order(uint64_t order_id);
    bool modify_order(uint64_t order_id, int64_t new_price, uint32_t new_qty);

    int64_t best_bid() const;
    int64_t best_ask() const;
    int64_t spread() const;
    int64_t mid_price() const;
    uint64_t total_bid_qty() const;
    uint64_t total_ask_qty() const;
    double order_book_imbalance() const;

    std::vector<DepthLevel> get_bid_depth(int levels = 5) const;
    std::vector<DepthLevel> get_ask_depth(int levels = 5) const;

    bool is_empty() const;
    size_t order_count() const;
    bool check_invariants() const;

    double calculate_vwap(uint64_t window_seconds = 60) const;
    const std::vector<Trade>& get_trades() const;
    const std::string& symbol() const;

private:
    struct OrderLocation {
        Side side = Side::BUY;
        int64_t price = 0;
        std::list<Order>::iterator it;
    };

    using BidBook = std::map<int64_t, PriceLevel, std::greater<int64_t>>;
    using AskBook = std::map<int64_t, PriceLevel>;

    bool validate_order(const Order& order) const;
    uint64_t available_liquidity(const Order& order) const;
    void remove_resting_order(PriceLevel& level, std::list<Order>::iterator it);
    void record_trade(std::vector<Trade>& session_trades, const Order& incoming,
                      const Order& resting, uint32_t fill_qty, uint64_t timestamp_ns);
    void rollback_trades(const std::vector<Trade>& trades,
                         std::vector<Trade>& session_trades, Order& incoming);
    void rest_order(Order& order, uint32_t remaining_qty);

    BidBook bids_;
    AskBook asks_;
    std::unordered_map<uint64_t, OrderLocation> order_map_;
    std::vector<Trade> trade_log_;
    uint64_t next_trade_id_ = 1;
    std::string symbol_;

    static constexpr size_t kInitialOrderCapacity = 131072;
    static constexpr size_t kInitialTradeCapacity = 131072;
};
