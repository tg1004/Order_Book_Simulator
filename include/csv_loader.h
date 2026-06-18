#pragma once

#include <string>
#include <vector>

#include "order.h"

std::vector<Order> load_orders_from_csv(const std::string& path);
