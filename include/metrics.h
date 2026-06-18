#pragma once

#include <cstdint>
#include <vector>

class MetricsCollector {
public:
    void start();
    void record(uint64_t latency_ns);
    void stop();

    double throughput() const;
    uint64_t p50_latency_ns() const;
    uint64_t p95_latency_ns() const;
    uint64_t p99_latency_ns() const;
    uint64_t p999_latency_ns() const;
    uint64_t max_latency_ns() const;
    uint64_t total_orders() const;

    void print_report() const;

private:
    uint64_t percentile_ns(double pct) const;

    std::vector<uint64_t> latencies_ns_;
    uint64_t start_time_ns_ = 0;
    uint64_t stop_time_ns_ = 0;
    uint64_t total_orders_ = 0;
    bool running_ = false;
};
