#include <gtest/gtest.h>

#include "matching_engine.h"
#include "order_generator.h"

TEST(StressTest, SustainedMixedWorkload) {
    MatchingEngine engine;
    engine.add_symbol("RELIANCE");

    OrderGenerator::Config cfg;
    cfg.num_orders = 50000;
    cfg.symbol = "RELIANCE";
    OrderGenerator generator(cfg);
    auto orders = generator.generate();

    OrderBook* book = engine.get_book("RELIANCE");
    ASSERT_NE(book, nullptr);

    for (const auto& order : orders) {
        if (order.type == Type::CANCEL && order.order_id != 0) {
            engine.cancel_order(order.symbol, order.order_id);
        } else if (order.type != Type::CANCEL) {
            Order mutable_order = order;
            engine.submit_order(mutable_order);
        }
        EXPECT_TRUE(book->check_invariants());
    }
}
