# High-Performance Order Book Simulator

C++17 matching engine that simulates an exchange order book with price-time priority, O(1) cancellation, and an optional terminal dashboard.

## Overview

This application simulates the core matching system inside a stock exchange. It:

- Accepts buy and sell orders for symbols such as RELIANCE, INFY, and TCS
- Stores unmatched orders in a sorted order book (bids and asks)
- Matches buyers and sellers by price-time priority
- Records every trade with price, quantity, and timestamp
- Measures throughput and latency in nanoseconds
- Optionally renders a live terminal dashboard with `ftxui`

**What it is not:** a trading bot, real exchange connector, web app, or cloud service. It runs entirely on your machine.

## Features

- **Order types:** LIMIT, MARKET, IOC, FOK, CANCEL
- **Matching:** price-time priority, partial fills, walk-the-book
- **O(1) cancel** via `std::list` iterator caching in `unordered_map`
- **Analytics:** spread, mid-price, VWAP, order book imbalance (OBI), market depth
- **Multi-symbol** routing through `MatchingEngine`
- **Synthetic order generation**, CSV replay, metrics, stress and benchmark tests
- **Optional extensions:** thread-per-symbol mode (`--threaded`), CSV loader

## Project Structure

```
Order_Book_Simulator/
│
├── CMakeLists.txt                  # Build configuration
├── README.md                       # Project documentation with benchmark results
├── order_book_architecture.md      # Full architecture reference
├── .gitignore
│
├── include/                        # Header files (.h)
│   ├── order.h                     # Order struct definition
│   ├── price_level.h               # PriceLevel struct
│   ├── order_book.h                # OrderBook class
│   ├── matching_engine.h           # MatchingEngine class
│   ├── trade.h                     # Trade struct
│   ├── order_generator.h           # Synthetic order generator
│   ├── metrics.h                   # Latency and throughput tracker
│   ├── display.h                   # Terminal UI renderer
│   └── csv_loader.h                # CSV order replay loader
│
├── src/                            # Implementation files (.cpp)
│   ├── order_book.cpp
│   ├── matching_engine.cpp
│   ├── order_generator.cpp
│   ├── metrics.cpp
│   ├── display.cpp
│   ├── csv_loader.cpp
│   └── main.cpp                    # Entry point
│
├── tests/                          # All test files
│   ├── unit/
│   │   ├── test_smoke.cpp
│   │   ├── test_order_add.cpp
│   │   ├── test_matching.cpp
│   │   ├── test_cancel.cpp
│   │   └── test_edge_cases.cpp
│   ├── integration/
│   │   ├── test_trading_session.cpp
│   │   ├── test_invariants.cpp
│   │   └── test_optional_extensions.cpp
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

> `build/` is created locally by CMake and is listed in `.gitignore`. It is not part of the source tree.

## Time Complexity

| Operation | Time Complexity | How achieved |
|---|---|---|
| Add limit order | O(log N) | `std::map` insert |
| Cancel order | **O(1)** | iterator stored in `order_map_` |
| Match market order | O(k log N) | k = number of price levels consumed |
| Get best bid/ask | **O(1)** | `std::map::begin()` |
| Get qty at price | **O(1)** | `PriceLevel::total_qty` field |
| Find order by ID | **O(1)** | `unordered_map` lookup |

*N = number of distinct price levels. k = number of price levels consumed in a single match.*

## Order Types

| Order Type | Description | Behaviour |
|---|---|---|
| **LIMIT** | Buy/sell at a specific price or better | Waits in book if no match |
| **MARKET** | Buy/sell immediately at best available price | Never enters book |
| **CANCEL** | Remove an existing order from the book | O(1) operation |
| **IOC** | Immediate Or Cancel | Fill what you can, cancel rest |
| **FOK** | Fill Or Kill | Fill completely or cancel entirely |

## Prerequisites

- C++17 compiler (GCC 9+, Clang 10+, MSVC 2019+)
- CMake 3.14+
- Git

## Build

```bash
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --parallel
```

On Windows with Visual Studio:

```powershell
mkdir build
cd build
cmake ..
cmake --build . --config Release --parallel
```

## Run

```bash
# Headless benchmark run (100K synthetic orders)
./order_book --no-ui

# Live terminal dashboard
./order_book

# Replay CSV orders
./order_book --no-ui --csv ../data/sample_orders.csv

# Enable per-symbol worker threads
./order_book --no-ui --threaded
```

Windows (from `build/`):

```powershell
.\Release\order_book.exe --no-ui
.\Release\order_book.exe
.\Release\order_book.exe --no-ui --csv ..\data\sample_orders.csv
```

## Test

```bash
ctest --output-on-failure
```

Windows:

```powershell
ctest --output-on-failure -C Release
```

Run benchmarks only:

```bash
./order_book_tests --gtest_filter=BenchmarkTest.*
```

## Performance Optimizations

Hot-path improvements applied in the matching engine:

- **O(1) order removal** — no full price-level scan when erasing filled orders
- **Pre-reserved** `order_map_` and `trade_log_` (131K capacity) to reduce rehash/realloc
- **Deferred duplicate-ID check** — hash lookup only when an order rests in the book
- **Single trade emplace** — one `emplace_back` to `trade_log_` per fill instead of two copies
- **Lock-free single-thread path** — `MatchingEngine` skips mutex when `--threaded` is off
- **MSVC `/Ob2`** — aggressive inline expansion in Release builds

## Benchmark Results (Synthetic Data)

Measured on **Windows 10**, **MSVC 2022**, **Release** build:

```powershell
.\Release\order_book.exe --no-ui
```

| Metric | Result |
|---|---|
| Orders processed | 89,972 |
| Throughput | **2,998,700 orders/sec** |
| p50 latency | **200 ns** |
| p95 latency | **500 ns** |
| p99 latency | **900 ns** |
| p99.9 latency | **5,000 ns** |
| max latency | **112,800 ns** |

**End-of-run book snapshot:**

| Symbol | Spread (paise) | Resting orders |
|---|---|---|
| RELIANCE | 485 | 7,988 |
| INFY | 0 | 0 |
| TCS | 0 | 0 |

### Comparison to Targets

| Metric | Minimum target | Good target | This run |
|---|---|---|---|
| Throughput | 1,000,000 orders/sec | 5,000,000 orders/sec | **2,998,700** (above minimum) |
| p50 latency | < 500 ns | < 100 ns | **200 ns** (meets minimum) |
| p99 latency | < 5,000 ns | < 500 ns | **900 ns** (meets minimum) |
| p99.9 latency | < 10,000 ns | < 1,000 ns | **5,000 ns** (meets minimum) |
| Cancel time | O(1) | O(1) | **O(1)** (confirmed by stress tests) |

> Results depend on hardware and build configuration. Always use **Release** builds for meaningful numbers. Debug builds on GCC/Clang enable AddressSanitizer.

### Automated Test Suite Benchmarks

The `order_book_tests` binary also includes:

- **Throughput:** 1M synthetic limit orders
- **Latency percentiles:** 100K samples
- **Cancel stress:** 500K add + 500K cancel (O(1) verification)
- **CSV loader round-trip**

```bash
./order_book_tests --gtest_filter=BenchmarkTest.*
```

## Libraries and Dependencies

| Library | Purpose | How to get |
|---|---|---|
| **C++ STL** | `std::map`, `std::list`, `std::unordered_map` | Built into C++ |
| **Google Test** | Unit and integration testing | CMake `FetchContent` |
| **ftxui** | Terminal UI dashboard | CMake `FetchContent` |
| **AddressSanitizer** | Memory bug detection (Debug) | GCC/Clang compiler flag |
| **Valgrind** | Memory leak detection | Linux only (`apt install valgrind`) |

## Testing Levels

| Level | Location | Coverage |
|---|---|---|
| Unit | `tests/unit/` | Matching, cancel, edge cases, smoke |
| Integration | `tests/integration/` | Trading sessions, invariants, multi-symbol |
| Stress | `tests/stress/` | Sustained mixed workload (50K orders) |
| Performance | `tests/performance/` | Throughput, latency, cancel stress, CSV |

**36 tests** across all levels. Run `check_invariants()` after operations in tests to catch book corruption early.

