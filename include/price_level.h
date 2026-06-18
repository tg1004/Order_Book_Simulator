#pragma once

#include <cstdint>
#include <list>

#include "order.h"

struct PriceLevel {
    int64_t price = 0;
    uint64_t total_qty = 0;
    std::list<Order> orders;
};
