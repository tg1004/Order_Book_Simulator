#pragma once

#include <string>

class MatchingEngine;
class MetricsCollector;

void run_dashboard(MatchingEngine& engine, MetricsCollector& metrics,
                   const std::string& symbol = "RELIANCE");
