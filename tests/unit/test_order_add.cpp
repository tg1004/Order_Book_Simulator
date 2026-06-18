#include <gtest/gtest.h>

#include "order_book.h"

namespace {

Order make_limit(uint64_t id, Side side, int64_t price, uint32_t qty,
                 uint64_t timestamp_ns = 0) {
    Order order;
    order.order_id = id;
    order.symbol = "RELIANCE";
    order.side = side;
    order.type = Type::LIMIT;
    order.price = price;
    order.quantity = qty;
    order.timestamp_ns = timestamp_ns;
    return order;
}

void assert_invariants(const OrderBook& book) {
    EXPECT_TRUE(book.check_invariants());
}

}  // namespace

TEST(OrderAddTest, AddsNonCrossingOrdersToBook) {
    OrderBook book("RELIANCE");

    Order sell = make_limit(1, Side::SELL, 50500, 100);
    auto trades = book.add_order(sell);
    assert_invariants(book);
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.best_ask(), 50500);
    EXPECT_EQ(book.order_count(), 1u);

    Order buy = make_limit(2, Side::BUY, 50000, 100);
    trades = book.add_order(buy);
    assert_invariants(book);
    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.best_bid(), 50000);
    EXPECT_EQ(book.order_count(), 2u);
    EXPECT_EQ(book.spread(), 500);
}
