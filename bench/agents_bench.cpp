#include <benchmark/benchmark.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <unordered_set>
#include <utility>

#include "agent_masks.hpp"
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

const sscan::LineitemView& table() {
    static const auto loaded = value_or_exit(sscan::load_lineitem(kDir));
    static const auto view = loaded.view();
    return view;
}

const sscan::Workload& workload(const std::string& file) {
    static std::map<std::string, sscan::Workload> loaded;
    if (!loaded.contains(file)) {
        loaded.emplace(file, value_or_exit(sscan::load_workload(kDir, file)));
    }
    return loaded.at(file);
}

// How many different masks the rows give. Grouping relies on this being small.
std::size_t count_masks(const std::string& file, std::size_t count) {
    static std::map<std::pair<std::string, std::size_t>, std::size_t> counted;
    const auto [entry, is_new] = counted.try_emplace({file, count}, 0);
    if (is_new) {
        const auto masks =
            sscan::build_agent_masks(table(), std::span(workload(file).agents).first(count));
        std::unordered_set<std::uint64_t> seen;
        for (std::size_t i = 0; i < table().rows(); ++i) {
            seen.insert(masks.for_row(table(), i));
        }
        entry->second = seen.size();
    }
    return entry->second;
}

// Runs one strategy for the first N agents in `file`. `scan` takes the table and the
// agents and returns one answer per agent.
template <typename Scan>
void run_agents(benchmark::State& state, const std::string& file, Scan scan) {
    const auto& view = table();
    const auto count = static_cast<std::size_t>(state.range(0));
    const auto agents = std::span(workload(file).agents).first(count);
    const auto expected = std::span(workload(file).expected).first(count);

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
    state.counters["masks"] = static_cast<double>(count_masks(file, count));
}

// Runs a benchmark on all three sets of agents, for 1 to 64 agents.
#define BENCHMARK_AGENTS(function)                                        \
    BENCHMARK_CAPTURE(function, similar, "agents.txt")                    \
        ->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond); \
    BENCHMARK_CAPTURE(function, varied, "agents_varied.txt")              \
        ->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond); \
    BENCHMARK_CAPTURE(function, worst, "agents_worst.txt")                \
        ->RangeMultiplier(2)->Range(1, 64)->Unit(benchmark::kMillisecond)

void BM_SeparateScans(benchmark::State& state, const char* file) {
    run_agents(state, file, sscan::separate_scans);
}
BENCHMARK_AGENTS(BM_SeparateScans);

void BM_SharedScan(benchmark::State& state, const char* file) {
    run_agents(state, file, [](const auto& rows, auto agents) {
        return value_or_exit(sscan::shared_scan(rows, agents));
    });
}
BENCHMARK_AGENTS(BM_SharedScan);

void BM_SharedScanLookup(benchmark::State& state, const char* file) {
    run_agents(state, file, [](const auto& rows, auto agents) {
        return value_or_exit(sscan::shared_scan_lookup(rows, agents));
    });
}
BENCHMARK_AGENTS(BM_SharedScanLookup);

void BM_SharedScanGrouped(benchmark::State& state, const char* file) {
    run_agents(state, file, [](const auto& rows, auto agents) {
        return value_or_exit(sscan::shared_scan_grouped(rows, agents));
    });
}
BENCHMARK_AGENTS(BM_SharedScanGrouped);

}  // namespace

BENCHMARK_MAIN();
