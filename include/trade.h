#pragma once

#include <cstdint>
#include <string>

struct Trade {
    uint64_t trade_id = 0;
    uint64_t buy_order_id = 0;
    uint64_t sell_order_id = 0;
    std::string symbol;
    int64_t price = 0;
    uint32_t quantity = 0;
    uint64_t timestamp_ns = 0;
};
