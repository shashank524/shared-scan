#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <utility>

#include "sscan/agents.hpp"
#include "sscan/shared_scan.hpp"
#include "sscan/workload.hpp"

namespace {

template <typename T>
T value_or_exit(std::expected<T, std::string> result) {
    if (!result) {
        std::fprintf(stderr, "%s\nRun: uv run scripts/generate_data.py --sf 1\n",
                     result.error().c_str());
        std::exit(1);
    }
    return std::move(*result);
}

const std::filesystem::path kDir = std::filesystem::path(SSCAN_DATA_DIR) / "sf1";

// Runs one strategy for the first N agents. `scan` takes the table and the agents
// and returns one answer per agent.
template <typename Scan>
void run_agents(benchmark::State& state, Scan scan) {
    static const auto table = value_or_exit(sscan::load_lineitem(kDir));
    static const auto workload = value_or_exit(sscan::load_workload(kDir));

    const auto view = table.view();
    const auto count = static_cast<std::size_t>(state.range(0));
    const auto agents = std::span(workload.agents).first(count);
    const auto expected = std::span(workload.expected).first(count);

    // A fast wrong answer is worthless, so check before timing.
    if (!std::ranges::equal(scan(view, agents), expected)) {
        state.SkipWithError("wrong answer: finish the exercise first");
        return;
    }
    for (auto _ : state) {
        benchmark::DoNotOptimize(scan(view, agents));
    }
    state.counters["queries/s"] = benchmark::Counter(
        static_cast<double>(count), benchmark::Counter::kIsIterationInvariantRate);
}

void BM_SeparateScans(benchmark::State& state) { run_agents(state, sscan::separate_scans); }
BENCHMARK(BM_SeparateScans)->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond);

void BM_SharedScan(benchmark::State& state) {
    run_agents(state, [](const auto& table, auto agents) {
        return value_or_exit(sscan::shared_scan(table, agents));
    });
}
BENCHMARK(BM_SharedScan)->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond);

void BM_SharedScanLookup(benchmark::State& state) {
    run_agents(state, [](const auto& table, auto agents) {
        return value_or_exit(sscan::shared_scan_lookup(table, agents));
    });
}
BENCHMARK(BM_SharedScanLookup)->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond);

void BM_SharedScanGrouped(benchmark::State& state) {
    run_agents(state, [](const auto& table, auto agents) {
        return value_or_exit(sscan::shared_scan_grouped(table, agents));
    });
}
BENCHMARK(BM_SharedScanGrouped)->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond);

}  // namespace

BENCHMARK_MAIN();
