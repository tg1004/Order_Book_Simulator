#pragma once

#include <cstdint>
#include <string>

enum class Side { BUY, SELL };
enum class Type { LIMIT, MARKET, IOC, FOK, CANCEL };
enum class Status { PENDING, PARTIAL, FILLED, CANCELLED };

struct Order {
    uint64_t order_id = 0;
    std::string symbol;
    Side side = Side::BUY;
    Type type = Type::LIMIT;
    int64_t price = 0;
    uint32_t quantity = 0;
    uint32_t filled_qty = 0;
    uint64_t timestamp_ns = 0;
    Status status = Status::PENDING;
};
