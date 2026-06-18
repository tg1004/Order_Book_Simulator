#include "metrics.h"

#include <algorithm>
#include <chrono>
#include <iostream>

void MetricsCollector::start() {
    latencies_ns_.clear();
    total_orders_ = 0;
    running_ = true;
    start_time_ns_ = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
}

void MetricsCollector::record(uint64_t latency_ns) {
    latencies_ns_.push_back(latency_ns);
    ++total_orders_;
}

void MetricsCollector::stop() {
    stop_time_ns_ = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch())
            .count());
    running_ = false;
}

double MetricsCollector::throughput() const {
    if (!running_ && stop_time_ns_ > start_time_ns_) {
        const double seconds =
            static_cast<double>(stop_time_ns_ - start_time_ns_) / 1'000'000'000.0;
        if (seconds <= 0.0) {
            return 0.0;
        }
        return static_cast<double>(total_orders_) / seconds;
    }
    return 0.0;
}

uint64_t MetricsCollector::percentile_ns(double pct) const {
    if (latencies_ns_.empty()) {
        return 0;
    }
    std::vector<uint64_t> sorted = latencies_ns_;
    std::sort(sorted.begin(), sorted.end());
    const size_t index = static_cast<size_t>(
        std::min<double>(sorted.size() - 1,
                         std::floor(pct * static_cast<double>(sorted.size()))));
    return sorted[index];
}

uint64_t MetricsCollector::p50_latency_ns() const {
    return percentile_ns(0.50);
}

uint64_t MetricsCollector::p95_latency_ns() const {
    return percentile_ns(0.95);
}

uint64_t MetricsCollector::p99_latency_ns() const {
    return percentile_ns(0.99);
}

uint64_t MetricsCollector::p999_latency_ns() const {
    return percentile_ns(0.999);
}

uint64_t MetricsCollector::max_latency_ns() const {
    if (latencies_ns_.empty()) {
        return 0;
    }
    return *std::max_element(latencies_ns_.begin(), latencies_ns_.end());
}

uint64_t MetricsCollector::total_orders() const {
    return total_orders_;
}

void MetricsCollector::print_report() const {
    std::cout << "Orders processed: " << total_orders_ << '\n';
    std::cout << "Throughput: " << throughput() << " orders/sec\n";
    std::cout << "p50:   " << p50_latency_ns() << " ns\n";
    std::cout << "p95:   " << p95_latency_ns() << " ns\n";
    std::cout << "p99:   " << p99_latency_ns() << " ns\n";
    std::cout << "p99.9: " << p999_latency_ns() << " ns\n";
    std::cout << "max:   " << max_latency_ns() << " ns\n";
}
