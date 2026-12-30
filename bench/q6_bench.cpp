#include <benchmark/benchmark.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <utility>

#include "sscan/q6.hpp"

namespace {

// Loaded once and shared by every benchmark, so loading is never timed.
const sscan::Lineitem& table() {
    static const sscan::Lineitem loaded = [] {
        const auto dir = std::filesystem::path(SSCAN_DATA_DIR) / "sf1";
        auto result = sscan::load_lineitem(dir);
        if (!result) {
            std::fprintf(stderr, "%s\nRun: uv run scripts/generate_data.py --sf 1\n",
                         result.error().c_str());
            std::exit(1);
        }
        return std::move(*result);
    }();
    return loaded;
}

std::int64_t expected_answer() {
    std::int64_t expected = -1;
    std::ifstream(std::filesystem::path(SSCAN_DATA_DIR) / "sf1" / "q6_expected.txt") >> expected;
    return expected;
}

void BM_Q6Scalar(benchmark::State& state) {
    const auto view = table().view();
    const sscan::Q6Params params;
    // A fast wrong answer is worthless, so check before timing.
    if (sscan::q6_scalar(view, params) != expected_answer()) {
        state.SkipWithError("wrong answer: finish q6_scalar first");
        return;
    }
    for (auto _ : state) {
        benchmark::DoNotOptimize(sscan::q6_scalar(view, params));
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(view.rows()));
}
BENCHMARK(BM_Q6Scalar)->Unit(benchmark::kMillisecond);

}  // namespace

BENCHMARK_MAIN();
