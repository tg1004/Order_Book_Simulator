#include "matching_engine.h"

#include <iostream>
#include <thread>

void MatchingEngine::add_symbol(const std::string& symbol) {
    if (thread_per_symbol_) {
        std::lock_guard<std::mutex> lock(mutex_);
        books_.emplace(symbol, OrderBook(symbol));
        return;
    }
    books_.emplace(symbol, OrderBook(symbol));
}

uint64_t MatchingEngine::submit_order(Order& order) {
    if (order.order_id == 0) {
        order.order_id = next_order_id_.fetch_add(1, std::memory_order_relaxed);
    }

    if (thread_per_symbol_) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = books_.find(order.symbol);
        if (it == books_.end()) {
            it = books_.emplace(order.symbol, OrderBook(order.symbol)).first;
        }
        std::thread worker([&it, &order]() { it->second.add_order(order); });
        worker.join();
        return order.order_id;
    }

    auto it = books_.find(order.symbol);
    if (it == books_.end()) {
        it = books_.emplace(order.symbol, OrderBook(order.symbol)).first;
    }
    it->second.add_order(order);
    return order.order_id;
}

bool MatchingEngine::cancel_order(const std::string& symbol, uint64_t order_id) {
    if (thread_per_symbol_) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = books_.find(symbol);
        if (it == books_.end()) {
            return false;
        }
        return it->second.cancel_order(order_id);
    }

    auto it = books_.find(symbol);
    if (it == books_.end()) {
        return false;
    }
    return it->second.cancel_order(order_id);
}

OrderBook* MatchingEngine::get_book(const std::string& symbol) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = books_.find(symbol);
    if (it == books_.end()) {
        return nullptr;
    }
    return &it->second;
}

const OrderBook* MatchingEngine::get_book(const std::string& symbol) const {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = books_.find(symbol);
    if (it == books_.end()) {
        return nullptr;
    }
    return &it->second;
}

void MatchingEngine::print_all_books() const {
    if (thread_per_symbol_) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& [symbol, book] : books_) {
            std::cout << symbol << " spread=" << book.spread()
                      << " orders=" << book.order_count() << '\n';
        }
        return;
    }

    for (const auto& [symbol, book] : books_) {
        std::cout << symbol << " spread=" << book.spread()
                  << " orders=" << book.order_count() << '\n';
    }
}

std::vector<std::string> MatchingEngine::symbols() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> names;
    names.reserve(books_.size());
    for (const auto& [symbol, book] : books_) {
        (void)book;
        names.push_back(symbol);
    }
    return names;
}

void MatchingEngine::enable_thread_per_symbol(bool enabled) {
    thread_per_symbol_ = enabled;
}

bool MatchingEngine::thread_per_symbol_enabled() const {
    return thread_per_symbol_;
}
