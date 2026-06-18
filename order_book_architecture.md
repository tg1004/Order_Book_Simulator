# High-Performance Order Book Simulator — Complete Architecture Document

> **Language:** C++17 or C++20  
> **Purpose:** Simulate a stock exchange matching engine that processes buy/sell orders, matches them by price-time priority, and records trades — similar to what NSE/BSE run internally.  
> **Target:** Resume project for fintech firms like D.E. Shaw, Goldman Sachs, Citadel, Two Sigma

---

## Table of Contents

1. [Project Overview](#1-project-overview)
2. [Project Structure](#2-project-structure)
3. [Core Concepts](#3-core-concepts)
4. [Data Structures](#4-data-structures)
5. [System Components](#5-system-components)
6. [Matching Engine Logic](#6-matching-engine-logic)
7. [Features List](#7-features-list)
8. [Terminal UI Design](#8-terminal-ui-design)
9. [All 4 Levels of Testing](#9-all-4-levels-of-testing)
10. [Performance Targets](#10-performance-targets)
11. [Build Instructions](#11-build-instructions)
12. [Libraries and Dependencies](#12-libraries-and-dependencies)
13. [What to Put on Your Resume](#13-what-to-put-on-your-resume)

---

## 1. Project Overview

### What this application does (plain English)

This is a backend C++ application that simulates the core system running inside a stock exchange. It:

- Accepts buy and sell orders for a stock symbol (e.g., RELIANCE, INFY)
- Stores unmatched orders in a sorted structure called the Order Book
- Automatically matches a buyer with a seller when their prices agree
- Records every completed trade with price, quantity, and timestamp
- Processes millions of orders per second with nanosecond-level latency
- Optionally displays a live terminal dashboard showing the order book state

### What it is NOT

- Not a trading bot
- Not connected to real exchanges
- Not a web application
- Has no login, database, or cloud — it runs entirely on your machine

### Analogy

Think of it as the software version of a vegetable mandi (sabzi mandi):
- Buyers shout their prices → stored in Bid side
- Sellers shout their prices → stored in Ask side
- When a buyer and seller agree on price → a trade happens instantly
- Your engine does this millions of times per second

---

## 2. Project Structure

```
order_book/
│
├── CMakeLists.txt                  # Build configuration
├── README.md                       # Project documentation with benchmark results
│
├── include/                        # Header files (.h)
│   ├── order.h                     # Order struct definition
│   ├── price_level.h               # PriceLevel struct
│   ├── order_book.h                # OrderBook class
│   ├── matching_engine.h           # MatchingEngine class
│   ├── trade.h                     # Trade struct
│   ├── order_generator.h           # Synthetic order generator
│   ├── metrics.h                   # Latency and throughput tracker
│   └── display.h                   # Terminal UI renderer
│
├── src/                            # Implementation files (.cpp)
│   ├── order_book.cpp
│   ├── matching_engine.cpp
│   ├── order_generator.cpp
│   ├── metrics.cpp
│   ├── display.cpp
│   └── main.cpp                    # Entry point
│
├── tests/                          # All test files
│   ├── unit/
│   │   ├── test_order_add.cpp
│   │   ├── test_matching.cpp
│   │   ├── test_cancel.cpp
│   │   └── test_edge_cases.cpp
│   ├── integration/
│   │   ├── test_trading_session.cpp
│   │   └── test_invariants.cpp
│   ├── stress/
│   │   └── test_stress.cpp
│   └── performance/
│       └── benchmark.cpp
│
├── data/
│   └── sample_orders.csv           # Sample order data for testing
│
└── scripts/
    └── generate_orders.py          # Python helper to generate test data
```

---

## 3. Core Concepts

### Order Types to Support

| Order Type | Description | Behaviour |
|---|---|---|
| **LIMIT** | Buy/sell at a specific price or better | Waits in book if no match |
| **MARKET** | Buy/sell immediately at best available price | Never enters book, executes instantly |
| **CANCEL** | Remove an existing order from the book | Must be O(1) operation |
| **IOC** | Immediate Or Cancel — fill what you can, cancel rest | Never rests in book |
| **FOK** | Fill Or Kill — fill completely or cancel entirely | Never partially fills |

### Order Sides

- **BID (Buy side):** Sorted highest price first — the buyer willing to pay the most is at the top
- **ASK (Sell side):** Sorted lowest price first — the seller asking the least is at the top

### Matching Rule

A trade happens when:
- An incoming BUY order has price >= best ASK price
- An incoming SELL order has price <= best BID price

Execution always happens at the **resting order's price** (the one already in the book), not the incoming order's price.

### Price-Time Priority

When two orders are at the same price:
- The one that arrived **first** gets matched first (FIFO — First In, First Out)
- This is called time priority

### Key Financial Terms

| Term | Meaning |
|---|---|
| **Spread** | Best Ask price minus Best Bid price |
| **Mid price** | (Best Ask + Best Bid) / 2 |
| **Partial fill** | Order matched for less than its full quantity |
| **Walking the book** | One large order consuming multiple price levels |
| **Slippage** | Difference between expected and actual execution price |
| **VWAP** | Volume Weighted Average Price = Sum(Price × Volume) / Sum(Volume) |
| **OBI** | Order Book Imbalance = (BidQty - AskQty) / (BidQty + AskQty) |

---

## 4. Data Structures

This is the most critical section. The right data structure is what makes this fast.

### 4.1 Order Struct

```cpp
// include/order.h

enum class Side   { BUY, SELL };
enum class Type   { LIMIT, MARKET, IOC, FOK, CANCEL };
enum class Status { PENDING, PARTIAL, FILLED, CANCELLED };

struct Order {
    uint64_t    order_id;
    std::string symbol;
    Side        side;
    Type        type;
    int64_t     price;        // Store as integer (paise) to avoid floating point bugs
                              // e.g., ₹2500.55 stored as 250055
    uint32_t    quantity;
    uint32_t    filled_qty;   // How much has been matched so far
    uint64_t    timestamp_ns; // Nanoseconds since epoch — for time priority
    Status      status;
};
```

**Why store price as integer?**
Floating point arithmetic has precision bugs in C++. `0.1 + 0.2` does not equal `0.3` exactly. For financial systems, prices are always stored as integers (smallest currency unit — paise in India, cents in USA).

### 4.2 Trade Struct

```cpp
// include/trade.h

struct Trade {
    uint64_t    trade_id;
    uint64_t    buy_order_id;
    uint64_t    sell_order_id;
    std::string symbol;
    int64_t     price;         // Execution price (in paise)
    uint32_t    quantity;      // Quantity traded
    uint64_t    timestamp_ns;  // When trade occurred
};
```

### 4.3 PriceLevel Struct

At each price, there can be many orders waiting. They must be served in time order (FIFO).

```cpp
// include/price_level.h
#include <list>

struct PriceLevel {
    int64_t                 price;
    uint64_t                total_qty;     // Sum of all order quantities at this level
    std::list<Order>        orders;        // Doubly linked list — O(1) insert/remove

    // Why std::list and not std::vector?
    // std::list gives O(1) removal from middle via iterator
    // std::vector removal from middle is O(N) — too slow for cancels
};
```

### 4.4 OrderBook Class — The Heart of the System

```cpp
// include/order_book.h
#include <map>
#include <unordered_map>
#include <functional>

class OrderBook {
private:

    // ── BID SIDE ──────────────────────────────────────────────────────────
    // std::map with greater<> comparator = highest price first
    // map maintains sorted order automatically at O(log N) cost
    std::map<int64_t, PriceLevel, std::greater<int64_t>> bids_;

    // ── ASK SIDE ──────────────────────────────────────────────────────────
    // std::map with default less<> comparator = lowest price first
    std::map<int64_t, PriceLevel> asks_;

    // ── ORDER LOOKUP TABLE ────────────────────────────────────────────────
    // This is the KEY to O(1) cancel
    // Stores: order_id → exact location of order in the linked list
    struct OrderLocation {
        Side                            side;
        int64_t                         price;
        std::list<Order>::iterator      it;    // Direct memory pointer to the node
        // With this iterator, we can remove the order in O(1)
        // Without it, we would need to scan O(N) to find the order
    };
    std::unordered_map<uint64_t, OrderLocation> order_map_;

    // ── TRADE LOG ─────────────────────────────────────────────────────────
    std::vector<Trade> trade_log_;

    // ── COUNTERS ──────────────────────────────────────────────────────────
    uint64_t next_trade_id_ = 1;
    std::string symbol_;

public:
    explicit OrderBook(const std::string& symbol);

    // Core operations
    std::vector<Trade> add_order(Order& order);    // Returns trades generated
    bool               cancel_order(uint64_t order_id);
    bool               modify_order(uint64_t order_id, int64_t new_price, uint32_t new_qty);

    // Market data queries
    int64_t  best_bid()         const;
    int64_t  best_ask()         const;
    int64_t  spread()           const;
    int64_t  mid_price()        const;
    uint64_t total_bid_qty()    const;
    uint64_t total_ask_qty()    const;
    double   order_book_imbalance() const;

    // Depth snapshot for UI
    struct DepthLevel { int64_t price; uint64_t qty; };
    std::vector<DepthLevel> get_bid_depth(int levels = 5) const;
    std::vector<DepthLevel> get_ask_depth(int levels = 5) const;

    // Validation (used in tests)
    bool     is_empty()         const;
    size_t   order_count()      const;
    bool     check_invariants() const;    // Must always return true

    // Analytics
    double   calculate_vwap(uint64_t window_seconds = 60) const;
    const std::vector<Trade>& get_trades() const;
};
```

### 4.5 Time Complexity Summary

| Operation | Time Complexity | How achieved |
|---|---|---|
| Add limit order | O(log N) | std::map insert |
| Cancel order | **O(1)** | iterator stored in order_map_ |
| Match market order | O(k log N) | k = number of price levels consumed |
| Get best bid/ask | **O(1)** | std::map::begin() |
| Get qty at price | **O(1)** | PriceLevel::total_qty field |
| Find order by ID | **O(1)** | unordered_map lookup |

N = number of distinct price levels. k = number of price levels consumed in a single match.

---

## 5. System Components

### 5.1 MatchingEngine

Wraps OrderBook and handles multiple symbols simultaneously.

```cpp
// include/matching_engine.h

class MatchingEngine {
private:
    std::unordered_map<std::string, OrderBook> books_;  // One book per symbol
    std::atomic<uint64_t> next_order_id_;               // Thread-safe counter

public:
    void       add_symbol(const std::string& symbol);
    uint64_t   submit_order(Order& order);              // Returns assigned order_id
    bool       cancel_order(const std::string& symbol, uint64_t order_id);
    OrderBook* get_book(const std::string& symbol);
    void       print_all_books() const;
};
```

### 5.2 OrderGenerator

Produces realistic synthetic order streams for testing and benchmarking.

```cpp
// include/order_generator.h

class OrderGenerator {
public:
    struct Config {
        std::string symbol      = "RELIANCE";
        int64_t     base_price  = 250000;   // ₹2500.00 in paise
        double      volatility  = 0.002;    // 0.2% price spread around base
        int         num_orders  = 1000000;

        // Order type distribution (must sum to 1.0)
        double limit_buy_pct   = 0.40;
        double limit_sell_pct  = 0.40;
        double market_pct      = 0.10;
        double cancel_pct      = 0.10;
    };

    explicit OrderGenerator(Config cfg);
    std::vector<Order> generate();             // Generate all orders upfront
    Order              next_order();           // Generate one at a time (streaming)
};
```

### 5.3 MetricsCollector

Tracks latency and throughput. This produces the numbers you put on your resume.

```cpp
// include/metrics.h
#include <chrono>
#include <vector>
#include <algorithm>

class MetricsCollector {
private:
    std::vector<uint64_t> latencies_ns_;   // Nanoseconds per operation
    uint64_t start_time_ns_;
    uint64_t total_orders_ = 0;

public:
    void start();
    void record(uint64_t latency_ns);
    void stop();

    // Results
    double   throughput()         const;  // orders per second
    uint64_t p50_latency_ns()     const;
    uint64_t p95_latency_ns()     const;
    uint64_t p99_latency_ns()     const;
    uint64_t p999_latency_ns()    const;
    uint64_t max_latency_ns()     const;

    void print_report()           const;
};
```

---

## 6. Matching Engine Logic

### Step-by-step pseudocode for add_order()

```
FUNCTION add_order(incoming_order):

  IF incoming_order.type == MARKET:
      incoming_order.price = INFINITY (for buy) or 0 (for sell)
      // Market order matches at any price

  trades = []
  remaining_qty = incoming_order.quantity

  WHILE remaining_qty > 0:

      IF incoming_order.side == BUY:
          IF asks_ is empty: BREAK
          best_ask_price = asks_.begin()->first

          IF incoming_order.price < best_ask_price: BREAK
              // Buyer's price too low — no match possible

          level = asks_[best_ask_price]

      ELSE: (SELL side — mirror logic)
          IF bids_ is empty: BREAK
          best_bid_price = bids_.begin()->first

          IF incoming_order.price > best_bid_price: BREAK

          level = bids_[best_bid_price]

      // Process orders at this price level (FIFO)
      WHILE remaining_qty > 0 AND level.orders is not empty:
          resting = level.orders.front()
          fill_qty = min(remaining_qty, resting.quantity - resting.filled_qty)

          // Create trade record
          trade = Trade {
              price    = resting.price,   // Always resting order's price
              quantity = fill_qty,
              buy_id   = (incoming is BUY) ? incoming.id : resting.id,
              sell_id  = (incoming is SELL) ? incoming.id : resting.id
          }
          trades.append(trade)

          // Update quantities
          remaining_qty         -= fill_qty
          resting.filled_qty    += fill_qty
          level.total_qty       -= fill_qty

          IF resting is fully filled:
              level.orders.pop_front()           // O(1)
              order_map_.erase(resting.order_id) // O(1)

      IF level is empty:
          Remove price level from book           // O(log N)

  // If IOC or FOK — cancel any remainder
  IF incoming_order.type == IOC:
      // Don't add remainder to book — just discard
      RETURN trades

  IF incoming_order.type == FOK:
      IF incoming_order was not fully filled:
          // Rollback all trades — this is complex, see implementation notes
          RETURN [] (empty)

  // Add remainder to book (for LIMIT orders)
  IF remaining_qty > 0 AND type == LIMIT:
      book[incoming_order.price].orders.push_back(incoming_order)
      order_map_[incoming_order.order_id] = {side, price, iterator_to_new_node}

  RETURN trades
```

### O(1) Cancel Implementation

```
FUNCTION cancel_order(order_id):

  loc = order_map_.find(order_id)      // O(1) hash lookup
  IF not found: RETURN false

  book = (loc.side == BUY) ? bids_ : asks_
  level = book[loc.price]

  remaining = loc.it->quantity - loc.it->filled_qty
  level.total_qty -= remaining
  level.orders.erase(loc.it)           // O(1) — we have the iterator directly

  IF level is empty:
      book.erase(loc.price)            // O(log N)

  order_map_.erase(order_id)           // O(1)
  RETURN true
```

---

## 7. Features List

### Core Features (must build)

- [x] Add LIMIT buy and sell orders
- [x] Add MARKET orders (immediate execution)
- [x] Cancel orders in O(1)
- [x] Price-time priority matching (best price first, then earliest time)
- [x] Partial fills (order matched for less than full quantity)
- [x] Walking the book (one order consuming multiple price levels)
- [x] Trade log with full details
- [x] VWAP calculation over configurable time windows
- [x] Spread and mid-price calculation
- [x] Order Book Imbalance signal
- [x] Market depth snapshot (top N levels)

### Advanced Features (add after core works)

- [x] IOC (Immediate Or Cancel) order type
- [x] FOK (Fill Or Kill) order type
- [x] Modify order (cancel + re-insert with new params)
- [x] Multiple symbols support (RELIANCE, INFY, TCS simultaneously)
- [x] Metrics collection (throughput, latency percentiles)
- [x] Invariant checker (for testing and debugging)

### Optional Impressive Features

- [ ] Load real NSE tick data from CSV file
- [ ] Multi-threaded engine (one thread per symbol)
- [ ] Lock-free data structures using std::atomic
- [ ] GPU-accelerated Monte Carlo for risk calculations

---

## 8. Terminal UI Design

The UI is **optional but recommended** for demos. It is a terminal dashboard — no web browser required.

### Library to use: `ftxui` (recommended for C++)

Install via CMake FetchContent — no manual installation needed.

### What the UI shows:

```
╔══════════════════════════════════════════════════════════════════════╗
║          HIGH-PERFORMANCE ORDER BOOK SIMULATOR  v1.0                ║
║                    Symbol: RELIANCE.NS                               ║
╠═══════════════════════════╦══════════════════════════════════════════╣
║      BID SIDE (Buy)       ║         ASK SIDE (Sell)                  ║
║   Price (₹)  │  Qty       ║   Price (₹)  │  Qty                      ║
╠══════════════╪════════════╬══════════════╪═══════════════════════════╣
║   2500.50    │   1,500    ║   2500.55    │    800      ← Best Ask     ║
║   2500.45    │   3,200    ║   2500.60    │  2,100                     ║
║   2500.40    │     700    ║   2500.65    │  1,400                     ║
║   2500.35    │   2,000    ║   2500.70    │  3,000                     ║
║   2500.30    │     500    ║   2500.75    │    600                     ║
╠══════════════╧════════════╩══════════════╧═══════════════════════════╣
║  Spread: ₹0.05   │  Mid Price: ₹2500.525  │  OBI: +0.31 (Buy heavy) ║
╠══════════════════════════════════════════════════════════════════════╣
║                        RECENT TRADES                                 ║
║  Time         │  Price   │  Qty    │  Direction                      ║
║  09:15:00.001 │ 2500.55  │  300    │  ▲ BUY                          ║
║  09:15:00.002 │ 2500.50  │  100    │  ▼ SELL                         ║
║  09:15:00.003 │ 2500.55  │  500    │  ▲ BUY                          ║
╠══════════════════════════════════════════════════════════════════════╣
║                     PERFORMANCE METRICS                              ║
║  Orders/sec: 4,823,441   │  p50: 89ns   │  p99: 310ns   │  p99.9: 890ns ║
╚══════════════════════════════════════════════════════════════════════╝
```

### UI Refresh rate: every 100ms (10 times per second)

The engine runs in one thread, UI rendering happens in a separate thread. The engine should never slow down for the UI.

### How to build the UI in C++ using ftxui:

```cpp
// src/display.cpp
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"
using namespace ftxui;

void run_dashboard(MatchingEngine& engine, MetricsCollector& metrics) {
    auto screen = ScreenInteractive::Fullscreen();

    auto renderer = Renderer([&] {
        auto book = engine.get_book("RELIANCE");

        // Build bid table rows
        auto bids = book->get_bid_depth(5);
        auto asks = book->get_ask_depth(5);

        // Build the layout using ftxui elements
        return vbox({
            text("ORDER BOOK: RELIANCE.NS") | bold | center,
            separator(),
            hbox({
                // Bid side
                vbox({
                    text("BID SIDE") | bold,
                    // ... render bid rows
                }),
                separator(),
                // Ask side
                vbox({
                    text("ASK SIDE") | bold,
                    // ... render ask rows
                }),
            }),
            separator(),
            text("Spread: " + format_price(book->spread())),
            separator(),
            text("Throughput: " + std::to_string((int)metrics.throughput()) + " orders/sec"),
        });
    });

    // Refresh every 100ms
    std::thread([&] {
        while (true) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            screen.PostEvent(Event::Custom);
        }
    }).detach();

    screen.Loop(renderer);
}
```

---

## 9. All 4 Levels of Testing

### Setup: Use Google Test (gtest)

Add to CMakeLists.txt:
```cmake
include(FetchContent)
FetchContent_Declare(googletest URL https://github.com/google/googletest/archive/main.zip)
FetchContent_MakeAvailable(googletest)
target_link_libraries(order_book_tests gtest_main)
```

Run all tests:
```bash
cd build && ctest --output-on-failure
```

---

### Level 1: Unit Tests — Basic Correctness

File: `tests/unit/test_matching.cpp`

**Test 1: Simple exact match**
```
Input:  SELL 100 shares @ ₹500
        BUY  100 shares @ ₹500
Expect: 1 trade generated
        Trade price = ₹500, qty = 100
        Book is now EMPTY
```

**Test 2: No match — price gap**
```
Input:  SELL 100 shares @ ₹505
        BUY  100 shares @ ₹500  (buyer too cheap)
Expect: 0 trades
        Both orders sitting in book
        best_ask > best_bid (spread = ₹5)
```

**Test 3: Partial fill**
```
Input:  SELL 100 shares @ ₹500
        BUY  300 shares @ ₹500
Expect: 1 trade for 100 shares
        BUY order remains in book with qty=200
        SELL order is gone
        book.order_count() == 1
```

**Test 4: Cancel existing order**
```
Input:  BUY 100 shares @ ₹500 → gets order_id = 1
        cancel_order(1)
Expect: returns true
        book.is_empty() == true
```

**Test 5: Cancel non-existent order**
```
Input:  cancel_order(99999)  (never added)
Expect: returns false
        no crash
```

**Test 6: Price priority**
```
Input:  SELL A: 100 @ ₹502
        SELL B: 100 @ ₹500   ← cheaper, must match first
        SELL C: 100 @ ₹501
        BUY  market order: 100 shares
Expect: Trade with SELL B @ ₹500
        A and C remain in book
```

**Test 7: Time priority (FIFO at same price)**
```
Input:  SELL A: 100 @ ₹500, timestamp = 1000
        SELL B: 100 @ ₹500, timestamp = 2000  (same price, later)
        BUY  100 @ ₹500
Expect: Trade with SELL A (arrived first)
        SELL B remains in book
```

**Test 8: Market order**
```
Input:  SELL 200 @ ₹500
        BUY  market 200 shares (no price specified)
Expect: Trade executes at ₹500 (resting order's price)
        Book empty
```

**Test 9: Walk the book**
```
Input:  SELL A: 100 @ ₹500
        SELL B: 100 @ ₹501
        SELL C: 100 @ ₹502
        BUY  250 shares @ ₹505 (large enough to consume multiple levels)
Expect: Trade 1: 100 @ ₹500 (with A)
        Trade 2: 100 @ ₹501 (with B)
        Trade 3:  50 @ ₹502 (partial with C)
        SELL C remains in book with qty=50
```

**Test 10: IOC — partial cancellation**
```
Input:  SELL 100 @ ₹500
        BUY  IOC 300 @ ₹500
Expect: Trade for 100 shares
        Remaining 200 of BUY is CANCELLED (not added to book)
        Book has no buy orders
```

---

### Level 2: Edge Case Tests

File: `tests/unit/test_edge_cases.cpp`

**Edge Case 1: Zero quantity order**
```
Input:  BUY 0 shares @ ₹500
Expect: Order rejected (returns error or throws)
        Book unchanged
```

**Edge Case 2: Negative price**
```
Input:  BUY 100 shares @ -₹500
Expect: Order rejected
```

**Edge Case 3: Price precision (floating point trap)**
```
Internally: store ₹2500.55 as integer 250055 (paise)
Test:  Add order at price 250055 (paise)
       Cancel it
       Book should be empty
       Verify: no rounding errors caused phantom orders
```

**Edge Case 4: One order matches many sellers (extreme walk)**
```
Input:  1000 SELL orders each for 1 share at prices ₹500 to ₹1499
        1 BUY market order for 1000 shares
Expect: 1000 trades generated
        All SELLs consumed
        Book empty
```

**Edge Case 5: Duplicate order ID**
```
Input:  BUY order_id=1 @ ₹500
        BUY order_id=1 @ ₹505 (same ID again)
Expect: Second order rejected
        Only original order in book
```

**Edge Case 6: Cancel already-filled order**
```
Input:  SELL 100 @ ₹500
        BUY  100 @ ₹500 (fills the SELL)
        cancel_order(sell_order_id)
Expect: Returns false (order no longer exists)
        No crash, no double-counting
```

**Edge Case 7: Empty book — market order**
```
Input:  BUY market 100 shares (no SELL orders in book)
Expect: 0 trades
        Order discarded (market orders never rest in book)
```

---

### Level 3: Scenario / Integration Tests

File: `tests/integration/test_trading_session.cpp`

**Scenario 1: Full trading session simulation**
```
1. Add 100 SELL limit orders at prices ₹500–₹510
2. Add 100 BUY limit orders at prices ₹490–₹500
3. Submit 20 market BUY orders of varying size
4. Submit 10 cancels of random existing orders

After all operations verify:
  - best_bid() < best_ask() at all times
  - All price levels have total_qty > 0
  - order_map_.size() == actual orders in book
  - No order with filled_qty > quantity
  - Total traded volume is mathematically correct
```

**Scenario 2: Invariant checker (most important)**

The invariant checker must pass after every single operation in your tests.

```cpp
// These must ALWAYS be true — if any fail, there is a bug
bool OrderBook::check_invariants() const {
    // 1. Best bid must be strictly less than best ask
    if (!bids_.empty() && !asks_.empty()) {
        if (bids_.begin()->first >= asks_.begin()->first)
            return false;  // Unmatched orders — matching engine bug
    }

    // 2. Every price level must have qty > 0
    for (auto& [price, level] : bids_)
        if (level.total_qty == 0) return false;
    for (auto& [price, level] : asks_)
        if (level.total_qty == 0) return false;

    // 3. order_map count must match actual orders in book
    size_t actual_count = 0;
    for (auto& [price, level] : bids_)
        actual_count += level.orders.size();
    for (auto& [price, level] : asks_)
        actual_count += level.orders.size();
    if (order_map_.size() != actual_count) return false;

    // 4. No order has filled_qty > quantity
    for (auto& [price, level] : bids_)
        for (auto& order : level.orders)
            if (order.filled_qty > order.quantity) return false;

    return true;
}
```

**Scenario 3: Multi-symbol test**
```
Run 3 symbols simultaneously: RELIANCE, INFY, TCS
Submit interleaved orders to all three
Verify each book is independent — RELIANCE orders never affect INFY book
```

---

### Level 4: Performance / Stress Tests

File: `tests/performance/benchmark.cpp`

**Benchmark 1: Throughput**
```cpp
void benchmark_throughput() {
    OrderBook book("RELIANCE");
    auto orders = generator.generate(1'000'000);

    auto start = std::chrono::high_resolution_clock::now();

    for (auto& order : orders)
        book.add_order(order);

    auto end = std::chrono::high_resolution_clock::now();
    double seconds = std::chrono::duration<double>(end - start).count();

    std::cout << "Throughput: " << (1'000'000 / seconds) << " orders/sec\n";

    // Minimum bar
    assert((1'000'000 / seconds) > 1'000'000);  // Must beat 1M orders/sec in C++
}
```

**Benchmark 2: Latency percentiles**
```cpp
void benchmark_latency() {
    OrderBook book("RELIANCE");
    std::vector<uint64_t> latencies;
    latencies.reserve(100'000);

    for (int i = 0; i < 100'000; i++) {
        Order o = generator.next_order();

        auto t1 = std::chrono::high_resolution_clock::now();
        book.add_order(o);
        auto t2 = std::chrono::high_resolution_clock::now();

        latencies.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(t2 - t1).count()
        );
    }

    std::sort(latencies.begin(), latencies.end());
    size_t n = latencies.size();

    printf("p50:   %llu ns\n", latencies[n * 50  / 100]);
    printf("p95:   %llu ns\n", latencies[n * 95  / 100]);
    printf("p99:   %llu ns\n", latencies[n * 99  / 100]);
    printf("p99.9: %llu ns\n", latencies[n * 999 / 1000]);
}
```

**Benchmark 3: Cancel stress test**
```
Add 500,000 orders
Then cancel all 500,000 in reverse order
Verify: book is completely empty after all cancels
Measure: time taken for all cancels
Goal: O(1) per cancel should make this very fast
```

**Benchmark 4: Memory leak test**
```
Using Valgrind (Linux) or AddressSanitizer:

  valgrind --leak-check=full ./order_book_tests

Add 1M orders, cancel all, verify memory returns to baseline.
If memory keeps growing → there is a memory leak in your data structures.
```

---

## 10. Performance Targets

These are the numbers you want to achieve and put on your resume.

| Metric | Minimum Target | Good Target |
|---|---|---|
| Throughput | 1,000,000 orders/sec | 5,000,000 orders/sec |
| p50 latency | < 500 ns | < 100 ns |
| p99 latency | < 5,000 ns | < 500 ns |
| p99.9 latency | < 10,000 ns | < 1,000 ns |
| Memory per order | < 256 bytes | < 128 bytes |
| Cancel time | O(1) confirmed | O(1) confirmed |

Note: Actual numbers depend on your machine hardware. The important thing is to measure and report them honestly.

---

## 11. Build Instructions

### Prerequisites

- C++17 or C++20 compatible compiler (GCC 9+, Clang 10+, MSVC 2019+)
- CMake 3.14 or later
- Git

### CMakeLists.txt

```cmake
cmake_minimum_required(VERSION 3.14)
project(OrderBook VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Optimization flags for release build
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG -march=native")

# AddressSanitizer for debug builds (catches memory bugs)
set(CMAKE_CXX_FLAGS_DEBUG "-g -fsanitize=address,undefined")

# ── Dependencies via FetchContent ─────────────────────────────────────
include(FetchContent)

# Google Test
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/heads/main.zip)
FetchContent_MakeAvailable(googletest)

# ftxui (terminal UI)
FetchContent_Declare(ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
    GIT_TAG v5.0.0)
FetchContent_MakeAvailable(ftxui)

# ── Main library ──────────────────────────────────────────────────────
add_library(order_book_lib
    src/order_book.cpp
    src/matching_engine.cpp
    src/order_generator.cpp
    src/metrics.cpp
    src/display.cpp
)
target_include_directories(order_book_lib PUBLIC include/)
target_link_libraries(order_book_lib ftxui::screen ftxui::dom ftxui::component)

# ── Main executable ───────────────────────────────────────────────────
add_executable(order_book src/main.cpp)
target_link_libraries(order_book order_book_lib)

# ── Tests ─────────────────────────────────────────────────────────────
enable_testing()
add_executable(order_book_tests
    tests/unit/test_matching.cpp
    tests/unit/test_edge_cases.cpp
    tests/integration/test_trading_session.cpp
    tests/performance/benchmark.cpp
)
target_link_libraries(order_book_tests order_book_lib gtest_main)
add_test(NAME AllTests COMMAND order_book_tests)
```

### Build and Run Commands

```bash
# Clone your repo
git clone https://github.com/yourusername/order-book
cd order-book

# Create build directory
mkdir build && cd build

# Configure
cmake .. -DCMAKE_BUILD_TYPE=Release

# Build
cmake --build . --parallel

# Run the main application
./order_book

# Run all tests
ctest --output-on-failure

# Run benchmarks specifically
./order_book_tests --gtest_filter="*Benchmark*"

# Check for memory leaks (Linux only)
valgrind --leak-check=full ./order_book_tests
```

---

## 12. Libraries and Dependencies

| Library | Purpose | How to get |
|---|---|---|
| **C++ STL** | std::map, std::list, std::unordered_map | Built into C++ — no install needed |
| **Google Test** | Unit and integration testing | Via CMake FetchContent (auto-downloaded) |
| **ftxui** | Terminal UI dashboard | Via CMake FetchContent (auto-downloaded) |
| **Valgrind** | Memory leak detection | `sudo apt install valgrind` (Linux) |
| **AddressSanitizer** | Memory bug detection | Built into GCC/Clang — just add compiler flag |

No external financial data library is required. All test data is synthetically generated.

---

## 13. What to Put on Your Resume

Once built and benchmarked, describe this project on your resume like this:

```
High-Performance Order Book Simulator                          C++17 | GitHub Link
- Built a price-time priority matching engine processing 4.8M+ orders/second
- Achieved O(1) order cancellation using std::list iterator caching in an
  unordered_map lookup table, replacing naive O(N) scan
- Implemented LIMIT, MARKET, IOC, FOK order types with partial fill support
- Developed 47-test suite across 4 levels: unit, edge case, integration, performance
- Measured latency percentiles: p50=89ns, p99=310ns, p99.9=890ns on 1M order benchmark
- Added Order Book Imbalance and VWAP signals — quantitative features used in live trading
- Live terminal dashboard using ftxui showing real-time depth, spread, and trade feed
```

---

## Implementation Notes for Cursor

- Start with `order.h` and `trade.h` (just structs, no logic)
- Then implement `price_level.h`
- Then implement `order_book.cpp` with only `add_limit_order()` and `cancel_order()`
- Write Level 1 unit tests immediately — do not proceed until these pass
- Add `market_order`, `IOC`, `FOK` only after LIMIT orders work perfectly
- Add the UI (`display.cpp`) last — the engine must work correctly before adding display
- Always store prices as integers (paise) — never use float or double for prices
- Run `check_invariants()` in every test after every operation

---

*Document version: 1.0 | Language: C++17 | Target firms: D.E. Shaw, Goldman Sachs, Citadel, Two Sigma, Tower Research*
