#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "order.h"

class OrderGenerator {
public:
    struct Config {
        std::string symbol = "RELIANCE";
        int64_t base_price = 250000;
        double volatility = 0.002;
        int num_orders = 1000000;
        double limit_buy_pct = 0.40;
        double limit_sell_pct = 0.40;
        double market_pct = 0.10;
        double cancel_pct = 0.10;
        uint64_t seed = 42;
    };

    explicit OrderGenerator(Config cfg);

    std::vector<Order> generate();
    Order next_order();

    void reset();
    void set_next_order_id(uint64_t id);

private:
    Order make_limit_order(Side side);
    Order make_market_order(Side side);
    int64_t random_price();

    Config cfg_;
    std::mt19937_64 rng_;
    std::uniform_real_distribution<double> unit_dist_{0.0, 1.0};
    std::uniform_int_distribution<uint32_t> qty_dist_{1, 500};
    uint64_t next_order_id_ = 1;
    uint64_t next_timestamp_ns_ = 1'000'000'000'000ULL;
    std::vector<uint64_t> live_order_ids_;
};
