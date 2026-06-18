#include "display.h"

#include <iomanip>
#include <sstream>
#include <thread>

#include "ftxui/component/component.hpp"
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"
#include "matching_engine.h"
#include "metrics.h"

using namespace ftxui;

namespace {

std::string format_price(int64_t paise) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2) << (static_cast<double>(paise) / 100.0);
    return oss.str();
}

Element render_depth_table(const std::vector<OrderBook::DepthLevel>& levels, bool bid) {
    std::vector<Element> rows;
    rows.push_back(hbox({text("Price (Rs)") | bold | size(WIDTH, EQUAL, 12),
                         text("Qty") | bold}));
  for (const auto& level : levels) {
        rows.push_back(hbox({text(format_price(level.price)) | size(WIDTH, EQUAL, 12),
                             text(std::to_string(level.qty))}));
    }
    while (rows.size() < 6) {
        rows.push_back(text(""));
    }
    return vbox(std::move(rows)) | (bid ? color(Color::Green) : color(Color::Red));
}

}  // namespace

void run_dashboard(MatchingEngine& engine, MetricsCollector& metrics,
                   const std::string& symbol) {
    auto screen = ScreenInteractive::Fullscreen();

    std::atomic<bool> running{true};
    std::thread refresher([&]() {
        while (running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            screen.PostEvent(Event::Custom);
        }
    });

    auto renderer = Renderer([&]() {
        const OrderBook* book = engine.get_book(symbol);
        if (book == nullptr) {
            return vbox({text("ORDER BOOK SIMULATOR") | bold | center,
                         text("Waiting for symbol: " + symbol) | center});
        }

        const auto bids = book->get_bid_depth(5);
        const auto asks = book->get_ask_depth(5);
        const auto& trades = book->get_trades();

        std::vector<Element> trade_rows;
        trade_rows.push_back(
            hbox({text("Time") | bold, text("Price") | bold, text("Qty") | bold}));
        const size_t start = trades.size() > 5 ? trades.size() - 5 : 0;
        for (size_t i = start; i < trades.size(); ++i) {
            const auto& trade = trades[i];
            trade_rows.push_back(hbox({text(std::to_string(trade.timestamp_ns)),
                                       text(format_price(trade.price)),
                                       text(std::to_string(trade.quantity))}));
        }

        const double obi = book->order_book_imbalance();
        std::ostringstream obi_text;
        obi_text << std::fixed << std::setprecision(2) << obi;
        if (obi > 0.0) {
            obi_text << " (Buy heavy)";
        } else if (obi < 0.0) {
            obi_text << " (Sell heavy)";
        }

        return vbox({
            text("HIGH-PERFORMANCE ORDER BOOK SIMULATOR v1.0") | bold | center,
            text("Symbol: " + symbol + ".NS") | center,
            separator(),
            hbox({
                vbox({text("BID SIDE (Buy)") | bold, render_depth_table(bids, true)}) | flex,
                separator(),
                vbox({text("ASK SIDE (Sell)") | bold, render_depth_table(asks, false)}) | flex,
            }),
            separator(),
            hbox({
                text("Spread: Rs " + format_price(book->spread())),
                text(" | "),
                text("Mid: Rs " + format_price(book->mid_price())),
                text(" | "),
                text("OBI: " + obi_text.str()),
            }),
            separator(),
            text("RECENT TRADES") | bold,
            vbox(trade_rows),
            separator(),
            hbox({
                text("Orders/sec: " + std::to_string(static_cast<int>(metrics.throughput()))),
                text(" | p50: " + std::to_string(metrics.p50_latency_ns()) + "ns"),
                text(" | p99: " + std::to_string(metrics.p99_latency_ns()) + "ns"),
                text(" | p99.9: " + std::to_string(metrics.p999_latency_ns()) + "ns"),
            }),
        });
    });

    screen.Loop(renderer);
    running.store(false);
    if (refresher.joinable()) {
        refresher.join();
    }
}
