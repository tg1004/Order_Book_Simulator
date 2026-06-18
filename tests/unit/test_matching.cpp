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

Order make_market(uint64_t id, Side side, uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = "RELIANCE";
    order.side = side;
    order.type = Type::MARKET;
    order.quantity = qty;
    return order;
}

Order make_ioc(uint64_t id, Side side, int64_t price, uint32_t qty) {
    Order order = make_limit(id, side, price, qty);
    order.type = Type::IOC;
    return order;
}

Order make_fok(uint64_t id, Side side, int64_t price, uint32_t qty) {
    Order order = make_limit(id, side, price, qty);
    order.type = Type::FOK;
    return order;
}

void assert_invariants(const OrderBook& book) {
    EXPECT_TRUE(book.check_invariants());
}

}  // namespace

TEST(MatchingTest, SimpleExactMatch) {
    OrderBook book("RELIANCE");

    Order sell = make_limit(1, Side::SELL, 50000, 100);
    book.add_order(sell);
    assert_invariants(book);

    Order buy = make_limit(2, Side::BUY, 50000, 100);
    auto trades = book.add_order(buy);
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, 50000);
    EXPECT_EQ(trades[0].quantity, 100u);
    EXPECT_TRUE(book.is_empty());
}

TEST(MatchingTest, NoMatchPriceGap) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50500, 100));
    auto trades = book.add_order(make_limit(2, Side::BUY, 50000, 100));
    assert_invariants(book);

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.order_count(), 2u);
    EXPECT_EQ(book.spread(), 500);
    EXPECT_GT(book.best_ask(), book.best_bid());
}

TEST(MatchingTest, PartialFill) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    auto trades = book.add_order(make_limit(2, Side::BUY, 50000, 300));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, 100u);
    EXPECT_EQ(book.order_count(), 1u);
    EXPECT_FALSE(book.is_empty());
}

TEST(MatchingTest, PricePriority) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50200, 100));
    book.add_order(make_limit(2, Side::SELL, 50000, 100));
    book.add_order(make_limit(3, Side::SELL, 50100, 100));

    auto trades = book.add_order(make_market(4, Side::BUY, 100));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, 50000);
    EXPECT_EQ(trades[0].sell_order_id, 2u);
    EXPECT_EQ(book.order_count(), 2u);
}

TEST(MatchingTest, TimePriorityFifo) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100, 1000));
    book.add_order(make_limit(2, Side::SELL, 50000, 100, 2000));

    auto trades = book.add_order(make_limit(3, Side::BUY, 50000, 100));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].sell_order_id, 1u);
    EXPECT_EQ(book.order_count(), 1u);
}

TEST(MatchingTest, MarketOrder) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 200));
    auto trades = book.add_order(make_market(2, Side::BUY, 200));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].price, 50000);
    EXPECT_TRUE(book.is_empty());
}

TEST(MatchingTest, WalkTheBook) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    book.add_order(make_limit(2, Side::SELL, 50100, 100));
    book.add_order(make_limit(3, Side::SELL, 50200, 100));

    auto trades = book.add_order(make_limit(4, Side::BUY, 50500, 250));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 3u);
    EXPECT_EQ(trades[0].price, 50000);
    EXPECT_EQ(trades[0].quantity, 100u);
    EXPECT_EQ(trades[1].price, 50100);
    EXPECT_EQ(trades[1].quantity, 100u);
    EXPECT_EQ(trades[2].price, 50200);
    EXPECT_EQ(trades[2].quantity, 50u);
    EXPECT_EQ(book.order_count(), 1u);
}

TEST(MatchingTest, IocPartialCancellation) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    auto trades = book.add_order(make_ioc(2, Side::BUY, 50000, 300));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 1u);
    EXPECT_EQ(trades[0].quantity, 100u);
    EXPECT_EQ(book.order_count(), 0u);
}

TEST(MatchingTest, FokFullFill) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    book.add_order(make_limit(2, Side::SELL, 50100, 100));

    auto trades = book.add_order(make_fok(3, Side::BUY, 50500, 200));
    assert_invariants(book);

    ASSERT_EQ(trades.size(), 2u);
    EXPECT_TRUE(book.is_empty());
}

TEST(MatchingTest, FokRejectInsufficientLiquidity) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::SELL, 50000, 100));
    auto trades = book.add_order(make_fok(2, Side::BUY, 50000, 300));
    assert_invariants(book);

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.order_count(), 1u);
}

TEST(MatchingTest, ModifyOrder) {
    OrderBook book("RELIANCE");

    book.add_order(make_limit(1, Side::BUY, 50000, 100));
    ASSERT_TRUE(book.modify_order(1, 50100, 150));
    assert_invariants(book);

    EXPECT_EQ(book.best_bid(), 50100);
    EXPECT_EQ(book.order_count(), 1u);
}
