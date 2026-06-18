#include <gtest/gtest.h>

#include "order.h"
#include "trade.h"
#include "price_level.h"

TEST(SmokeTest, OrderDefaults) {
    Order order;
    EXPECT_EQ(order.type, Type::LIMIT);
    EXPECT_EQ(order.side, Side::BUY);
    EXPECT_EQ(order.status, Status::PENDING);
}

TEST(SmokeTest, TradeDefaults) {
    Trade trade;
    EXPECT_EQ(trade.quantity, 0u);
    EXPECT_EQ(trade.price, 0);
}

TEST(SmokeTest, PriceLevelConstructs) {
    PriceLevel level;
    EXPECT_TRUE(level.orders.empty());
    EXPECT_EQ(level.total_qty, 0u);
}
