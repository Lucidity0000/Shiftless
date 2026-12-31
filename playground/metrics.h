#pragma once
#include "mori.h"
#include <atomic>

namespace mori::play {
struct Metric {
    Text name, description;
    size_t samples{};
    double p50{}, p95{}, p99{}, worst{};
    // Microseconds, one p95 per chronological block of equal size.
    std::vector<double> trend;
};

struct Report {
    std::vector<Metric> rows;
    // Warm totals for the process running the benchmark, including its UI.
    size_t privateKiB{}, workingKiB{}, packBytes{}, sessionBytes{};
    bool cancelled{};
};

// Run on a background thread with an immutable lexicon. Progress is a percent.
// On cancellation only fully measured rows are returned.
Report benchmark(const Lexicon&,const std::atomic_bool& cancel,std::atomic_int& progress);
}
