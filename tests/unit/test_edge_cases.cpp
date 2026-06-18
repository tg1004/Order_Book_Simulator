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

Order make_market(uint64_t id, Side side, uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = "RELIANCE";
    order.side = side;
    order.type = Type::MARKET;
    order.quantity = qty;
    return order;
}

void assert_invariants(const OrderBook& book) {
    EXPECT_TRUE(book.check_invariants());
}

}  // namespace

TEST(EdgeCasesTest, RejectsZeroQuantity) {
    OrderBook book("RELIANCE");
    Order order = make_limit(1, Side::BUY, 50000, 0);
    EXPECT_TRUE(book.add_order(order).empty());
    EXPECT_TRUE(book.is_empty());
    assert_invariants(book);
}

TEST(EdgeCasesTest, RejectsNegativePrice) {
    OrderBook book("RELIANCE");
    Order order = make_limit(1, Side::BUY, -500, 100);
    EXPECT_TRUE(book.add_order(order).empty());
    assert_invariants(book);
}

TEST(EdgeCasesTest, IntegerPricePrecision) {
    OrderBook book("RELIANCE");
    Order order = make_limit(1, Side::BUY, 250055, 100);
    book.add_order(order);
    assert_invariants(book);
    EXPECT_TRUE(book.cancel_order(1));
    EXPECT_TRUE(book.is_empty());
    assert_invariants(book);
}

TEST(EdgeCasesTest, ExtremeWalkTheBook) {
    OrderBook book("RELIANCE");

    for (int i = 0; i < 1000; ++i) {
        book.add_order(make_limit(static_cast<uint64_t>(i + 1), Side::SELL, 50000 + i, 1));
    }

    auto trades = book.add_order(make_market(2000, Side::BUY, 1000));
    assert_invariants(book);

    EXPECT_EQ(trades.size(), 1000u);
    EXPECT_TRUE(book.is_empty());
}

TEST(EdgeCasesTest, RejectsDuplicateOrderId) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::BUY, 50000, 100));
    auto trades = book.add_order(make_limit(1, Side::BUY, 50500, 100));
    assert_invariants(book);

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.order_count(), 1u);
    EXPECT_EQ(book.best_bid(), 50000);
}

TEST(EdgeCasesTest, MarketOrderOnEmptyBook) {
    OrderBook book("RELIANCE");
    auto trades = book.add_order(make_market(1, Side::BUY, 100));
    assert_invariants(book);

    EXPECT_TRUE(trades.empty());
    EXPECT_TRUE(book.is_empty());
}
