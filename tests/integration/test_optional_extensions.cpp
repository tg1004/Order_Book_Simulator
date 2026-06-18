#include <gtest/gtest.h>

#include "csv_loader.h"
#include "matching_engine.h"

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

}  // namespace

TEST(OptionalExtensionsTest, ThreadPerSymbolMode) {
    MatchingEngine engine;
    engine.enable_thread_per_symbol(true);
    EXPECT_TRUE(engine.thread_per_symbol_enabled());

    engine.add_symbol("RELIANCE");
    engine.add_symbol("INFY");

    Order reliance = make_limit("RELIANCE", 1, Side::BUY, 250000, 100);
    Order infy = make_limit("INFY", 2, Side::SELL, 150000, 50);

    engine.submit_order(reliance);
    engine.submit_order(infy);

    EXPECT_EQ(engine.get_book("RELIANCE")->order_count(), 1u);
    EXPECT_EQ(engine.get_book("INFY")->order_count(), 1u);
    EXPECT_TRUE(engine.get_book("RELIANCE")->check_invariants());
    EXPECT_TRUE(engine.get_book("INFY")->check_invariants());
}

TEST(OptionalExtensionsTest, CsvLoaderReadsOrders) {
    const auto orders =
        load_orders_from_csv(std::string(PROJECT_SOURCE_DIR) + "/data/sample_orders.csv");
    ASSERT_GE(orders.size(), 1u);
    EXPECT_FALSE(orders.front().symbol.empty());
}
