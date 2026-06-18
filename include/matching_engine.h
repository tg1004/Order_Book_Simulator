#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "order.h"
#include "order_book.h"

class MatchingEngine {
public:
    void add_symbol(const std::string& symbol);
    uint64_t submit_order(Order& order);
    bool cancel_order(const std::string& symbol, uint64_t order_id);
    OrderBook* get_book(const std::string& symbol);
    const OrderBook* get_book(const std::string& symbol) const;
    void print_all_books() const;

    std::vector<std::string> symbols() const;

    void enable_thread_per_symbol(bool enabled);
    bool thread_per_symbol_enabled() const;

private:
    std::unordered_map<std::string, OrderBook> books_;
    std::atomic<uint64_t> next_order_id_{1};
    mutable std::mutex mutex_;
    bool thread_per_symbol_ = false;
};
