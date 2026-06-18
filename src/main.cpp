#include <atomic>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "csv_loader.h"
#include "display.h"
#include "matching_engine.h"
#include "metrics.h"
#include "order_generator.h"

namespace {

bool has_flag(int argc, char** argv, const std::string& flag) {
    for (int i = 1; i < argc; ++i) {
        if (flag == argv[i]) {
            return true;
        }
    }
    return false;
}

std::string get_arg(int argc, char** argv, const std::string& key,
                    const std::string& default_value) {
    for (int i = 1; i < argc - 1; ++i) {
        if (key == argv[i]) {
            return argv[i + 1];
        }
    }
    return default_value;
}

void run_headless(MatchingEngine& engine, std::vector<Order>& orders,
                  MetricsCollector& metrics) {
    metrics.start();
    for (auto& order : orders) {
        if (order.type == Type::CANCEL) {
            engine.cancel_order(order.symbol, order.order_id);
            continue;
        }
        const auto start = std::chrono::high_resolution_clock::now();
        engine.submit_order(order);
        const auto end = std::chrono::high_resolution_clock::now();
        metrics.record(static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()));
    }
    metrics.stop();
    metrics.print_report();
    engine.print_all_books();
}

}  // namespace

int main(int argc, char** argv) {
    const bool no_ui = has_flag(argc, argv, "--no-ui");
    const bool threaded = has_flag(argc, argv, "--threaded");
    const std::string symbol = get_arg(argc, argv, "--symbol", "RELIANCE");
    const std::string csv_path = get_arg(argc, argv, "--csv", "");

    MatchingEngine engine;
  engine.add_symbol(symbol);
    engine.add_symbol("INFY");
    engine.add_symbol("TCS");
    if (threaded) {
        engine.enable_thread_per_symbol(true);
    }

    OrderGenerator::Config cfg;
    cfg.symbol = symbol;
    cfg.num_orders = 100000;
    OrderGenerator generator(cfg);

    std::vector<Order> orders;
    if (!csv_path.empty()) {
        orders = load_orders_from_csv(csv_path);
    } else {
        orders = generator.generate();
    }

    MetricsCollector metrics;

    if (no_ui) {
        run_headless(engine, orders, metrics);
        return 0;
    }

    std::atomic<bool> feed_running{true};
    std::thread feed_thread([&]() {
        metrics.start();
        for (auto& order : orders) {
            if (!feed_running.load()) {
                break;
            }
            if (order.type == Type::CANCEL) {
                engine.cancel_order(order.symbol, order.order_id);
                continue;
            }
            const auto start = std::chrono::high_resolution_clock::now();
            engine.submit_order(order);
            const auto end = std::chrono::high_resolution_clock::now();
            metrics.record(static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()));
            std::this_thread::sleep_for(std::chrono::microseconds(50));
        }
        metrics.stop();
        feed_running.store(false);
    });

    run_dashboard(engine, metrics, symbol);
    feed_running.store(false);
    if (feed_thread.joinable()) {
        feed_thread.join();
    }

    return 0;
}
