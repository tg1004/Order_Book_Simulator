#include "order_generator.h"

#include <cmath>

OrderGenerator::OrderGenerator(Config cfg) : cfg_(std::move(cfg)), rng_(cfg_.seed) {}

void OrderGenerator::reset() {
    rng_.seed(cfg_.seed);
    next_order_id_ = 1;
    next_timestamp_ns_ = 1'000'000'000'000ULL;
    live_order_ids_.clear();
}

void OrderGenerator::set_next_order_id(uint64_t id) {
    next_order_id_ = id;
}

int64_t OrderGenerator::random_price() {
    const double noise = unit_dist_(rng_) * 2.0 - 1.0;
    const double delta = cfg_.base_price * cfg_.volatility * noise;
    return static_cast<int64_t>(std::llround(cfg_.base_price + delta));
}

Order OrderGenerator::make_limit_order(Side side) {
    Order order;
    order.order_id = next_order_id_++;
    order.symbol = cfg_.symbol;
    order.side = side;
    order.type = Type::LIMIT;
    order.price = random_price();
    order.quantity = qty_dist_(rng_);
    order.timestamp_ns = next_timestamp_ns_++;
    live_order_ids_.push_back(order.order_id);
    return order;
}

Order OrderGenerator::make_market_order(Side side) {
    Order order;
    order.order_id = next_order_id_++;
    order.symbol = cfg_.symbol;
    order.side = side;
    order.type = Type::MARKET;
    order.price = 0;
    order.quantity = qty_dist_(rng_);
    order.timestamp_ns = next_timestamp_ns_++;
    return order;
}

Order OrderGenerator::next_order() {
    const double roll = unit_dist_(rng_);
    const double cancel_threshold = cfg_.limit_buy_pct + cfg_.limit_sell_pct + cfg_.market_pct;

    if (roll < cfg_.limit_buy_pct) {
        return make_limit_order(Side::BUY);
    }
    if (roll < cfg_.limit_buy_pct + cfg_.limit_sell_pct) {
        return make_limit_order(Side::SELL);
    }
    if (roll < cancel_threshold) {
        return make_market_order(unit_dist_(rng_) < 0.5 ? Side::BUY : Side::SELL);
    }

    Order cancel_order;
    cancel_order.type = Type::CANCEL;
    cancel_order.symbol = cfg_.symbol;
    cancel_order.timestamp_ns = next_timestamp_ns_++;
    if (!live_order_ids_.empty()) {
        cancel_order.order_id = live_order_ids_.back();
        live_order_ids_.pop_back();
    } else {
        cancel_order.order_id = 0;
    }
    return cancel_order;
}

std::vector<Order> OrderGenerator::generate() {
    std::vector<Order> orders;
    orders.reserve(static_cast<size_t>(cfg_.num_orders));
    reset();
    for (int i = 0; i < cfg_.num_orders; ++i) {
        orders.push_back(next_order());
    }
    return orders;
}
