#include <gtest/gtest.h>

#include "order_book.h"

namespace {

Order make_limit(uint64_t id, Side side, int64_t price, uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = "RELIANCE";
    order.side = side;
    order.type = Type::LIMIT;
    order.price = price;
    order.quantity = qty;
    return order;
}

}  // namespace

TEST(InvariantsTest, HoldsAfterSequentialOperations) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50100, 100));
    EXPECT_TRUE(book.check_invariants());

    book.add_order(make_limit(2, Side::BUY, 50000, 50));
    EXPECT_TRUE(book.check_invariants());

    book.add_order(make_limit(3, Side::BUY, 50100, 100));
    EXPECT_TRUE(book.check_invariants());

    book.cancel_order(1);
    EXPECT_TRUE(book.check_invariants());
}

TEST(InvariantsTest, AnalyticsQueriesPreserveInvariants) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50200, 100));
    book.add_order(make_limit(2, Side::BUY, 50000, 200));
    book.add_order(make_limit(3, Side::SELL, 50300, 50));

    EXPECT_GT(book.spread(), 0);
    EXPECT_GT(book.mid_price(), 0);
    EXPECT_NE(book.total_bid_qty(), 0u);
    EXPECT_NE(book.total_ask_qty(), 0u);
    EXPECT_FALSE(book.get_bid_depth(3).empty());
    EXPECT_FALSE(book.get_ask_depth(3).empty());
    EXPECT_TRUE(book.check_invariants());
}

TEST(InvariantsTest, VwapAndObiAfterTrades) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    book.add_order(make_limit(2, Side::BUY, 50000, 100));

    EXPECT_DOUBLE_EQ(book.calculate_vwap(60), 50000.0);
    EXPECT_TRUE(book.is_empty());
    EXPECT_EQ(book.get_trades().size(), 1u);
    EXPECT_TRUE(book.check_invariants());
}
