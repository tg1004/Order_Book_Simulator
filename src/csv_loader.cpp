#include "csv_loader.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

Side parse_side(const std::string& value) {
    if (value == "BUY") {
        return Side::BUY;
    }
    if (value == "SELL") {
        return Side::SELL;
    }
    throw std::runtime_error("invalid side in csv: " + value);
}

Type parse_type(const std::string& value) {
    if (value == "LIMIT") {
        return Type::LIMIT;
    }
    if (value == "MARKET") {
        return Type::MARKET;
    }
    if (value == "IOC") {
        return Type::IOC;
    }
    if (value == "FOK") {
        return Type::FOK;
    }
    if (value == "CANCEL") {
        return Type::CANCEL;
    }
    throw std::runtime_error("invalid type in csv: " + value);
}

}  // namespace

std::vector<Order> load_orders_from_csv(const std::string& path) {
    std::ifstream input(path);
    if (!input) {
        throw std::runtime_error("failed to open csv: " + path);
    }

    std::vector<Order> orders;
    std::string line;
    std::getline(input, line);

    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        std::stringstream ss(line);
        std::string token;
        std::vector<std::string> fields;
        while (std::getline(ss, token, ',')) {
            fields.push_back(token);
        }
        if (fields.size() < 7) {
            continue;
        }

        Order order;
        order.order_id = std::stoull(fields[0]);
        order.symbol = fields[1];
        order.side = parse_side(fields[2]);
        order.type = parse_type(fields[3]);
        order.price = std::stoll(fields[4]);
        order.quantity = static_cast<uint32_t>(std::stoul(fields[5]));
        order.timestamp_ns = std::stoull(fields[6]);
        orders.push_back(order);
    }

    return orders;
}
