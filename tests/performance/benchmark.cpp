#include <gtest/gtest.h>

#include <chrono>

#include "csv_loader.h"
#include "matching_engine.h"
#include "metrics.h"
#include "order_book.h"
#include "order_generator.h"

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

TEST(BenchmarkTest, ThroughputOneMillionOrders) {
    OrderBook book("RELIANCE");

    OrderGenerator::Config cfg;
    cfg.num_orders = 1'000'000;
    cfg.limit_buy_pct = 0.5;
    cfg.limit_sell_pct = 0.5;
    cfg.market_pct = 0.0;
    cfg.cancel_pct = 0.0;
    OrderGenerator generator(cfg);
    auto orders = generator.generate();

    const auto start = std::chrono::high_resolution_clock::now();
    for (auto order : orders) {
        book.add_order(order);
    }
    const auto end = std::chrono::high_resolution_clock::now();

    const double seconds =
        std::chrono::duration<double>(end - start).count();
    const double throughput = 1'000'000.0 / seconds;

    std::cout << "Throughput: " << throughput << " orders/sec\n";
    EXPECT_GT(throughput, 100'000.0);
    EXPECT_TRUE(book.check_invariants());
}

TEST(BenchmarkTest, LatencyPercentiles) {
    OrderBook book("RELIANCE");

    OrderGenerator::Config cfg;
    cfg.num_orders = 100'000;
    cfg.limit_buy_pct = 0.5;
    cfg.limit_sell_pct = 0.5;
    cfg.market_pct = 0.0;
    cfg.cancel_pct = 0.0;
    OrderGenerator generator(cfg);

    MetricsCollector metrics;
    metrics.start();
    for (int i = 0; i < 100'000; ++i) {
        Order order = generator.next_order();
        const auto t1 = std::chrono::high_resolution_clock::now();
        book.add_order(order);
        const auto t2 = std::chrono::high_resolution_clock::now();
        metrics.record(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1).count()));
    }
    metrics.stop();
    metrics.print_report();

    EXPECT_GT(metrics.p50_latency_ns(), 0u);
    EXPECT_TRUE(book.check_invariants());
}

TEST(BenchmarkTest, CancelStress) {
    OrderBook book("RELIANCE");

    for (uint64_t id = 1; id <= 500'000; ++id) {
        book.add_order(make_limit(id, Side::BUY, 50000 + static_cast<int64_t>(id % 100), 1));
    }
    EXPECT_EQ(book.order_count(), 500'000u);

    const auto start = std::chrono::high_resolution_clock::now();
    for (uint64_t id = 500'000; id >= 1; --id) {
        EXPECT_TRUE(book.cancel_order(id));
        if (id == 1) {
            break;
        }
    }
    const auto end = std::chrono::high_resolution_clock::now();

    const double seconds =
        std::chrono::duration<double>(end - start).count();
    std::cout << "Cancel stress completed in " << seconds << " sec\n";

    EXPECT_TRUE(book.is_empty());
    EXPECT_TRUE(book.check_invariants());
}

TEST(BenchmarkTest, CsvLoaderRoundTrip) {
    const auto orders = load_orders_from_csv(std::string(PROJECT_SOURCE_DIR) + "/data/sample_orders.csv");
    ASSERT_FALSE(orders.empty());

    MatchingEngine engine;
    for (const auto& order : orders) {
        engine.add_symbol(order.symbol);
        Order mutable_order = order;
        engine.submit_order(mutable_order);
    }

    EXPECT_NE(engine.get_book(orders.front().symbol), nullptr);
}
