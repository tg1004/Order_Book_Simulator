#include <gtest/gtest.h>

#include <random>

#include "matching_engine.h"
#include "order_book.h"

namespace {

Order make_limit(const std::string& symbol, uint64_t id, Side side, int64_t price,
                 uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = symbol;
    order.side = side;
    order.type = Type::LIMIT;
    order.price = price;
    order.quantity = qty;
    return order;
}

Order make_market(const std::string& symbol, uint64_t id, Side side, uint32_t qty) {
    Order order;
    order.order_id = id;
    order.symbol = symbol;
    order.side = side;
    order.type = Type::MARKET;
    order.quantity = qty;
    return order;
}

}  // namespace

TEST(TradingSessionTest, FullSessionMaintainsInvariants) {
    MatchingEngine engine;
    engine.add_symbol("RELIANCE");
    OrderBook* book = engine.get_book("RELIANCE");
    ASSERT_NE(book, nullptr);

    uint64_t id = 1;
    for (int price = 50000; price <= 51000; price += 10) {
        Order sell = make_limit("RELIANCE", id++, Side::SELL, price, 50);
        engine.submit_order(sell);
        EXPECT_TRUE(book->check_invariants());
    }

    for (int price = 49000; price <= 50000; price += 10) {
        Order buy = make_limit("RELIANCE", id++, Side::BUY, price, 50);
        engine.submit_order(buy);
        EXPECT_TRUE(book->check_invariants());
    }

    std::mt19937 rng(7);
    std::uniform_int_distribution<int> size_dist(10, 80);
    for (int i = 0; i < 20; ++i) {
        Order market = make_market("RELIANCE", id++, Side::BUY,
                                   static_cast<uint32_t>(size_dist(rng)));
        engine.submit_order(market);
        EXPECT_TRUE(book->check_invariants());
    }

    if (book->order_count() > 10) {
        for (int i = 0; i < 10; ++i) {
            engine.cancel_order("RELIANCE", static_cast<uint64_t>(i + 1));
            EXPECT_TRUE(book->check_invariants());
        }
    }

    if (book->best_bid() > 0 && book->best_ask() > 0) {
        EXPECT_LT(book->best_bid(), book->best_ask());
    }
}

TEST(TradingSessionTest, MultiSymbolIndependence) {
    MatchingEngine engine;
    engine.add_symbol("RELIANCE");
    engine.add_symbol("INFY");
    engine.add_symbol("TCS");

    Order reliance = make_limit("RELIANCE", 1, Side::BUY, 250000, 100);
    Order infy = make_limit("INFY", 2, Side::SELL, 150000, 200);
    Order tcs = make_limit("TCS", 3, Side::BUY, 350000, 50);

    engine.submit_order(reliance);
    engine.submit_order(infy);
    engine.submit_order(tcs);

    EXPECT_EQ(engine.get_book("RELIANCE")->order_count(), 1u);
    EXPECT_EQ(engine.get_book("INFY")->order_count(), 1u);
    EXPECT_EQ(engine.get_book("TCS")->order_count(), 1u);
    EXPECT_EQ(engine.get_book("RELIANCE")->best_bid(), 250000);
    EXPECT_EQ(engine.get_book("INFY")->best_ask(), 150000);
    EXPECT_EQ(engine.get_book("TCS")->best_bid(), 350000);
}
