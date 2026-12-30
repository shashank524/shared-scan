#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <vector>

#include "sscan/shared_scan.hpp"
#include "sscan/workload.hpp"

namespace {

using Answers = std::vector<std::int64_t>;

constexpr std::uint32_t kAllRegions = 0b11111;

// Five rows that all pass the default filter, one per region.
// Their revenues are 6, 60, 600, 6000 and 60000.
sscan::Lineitem one_row_per_region() {
    const auto day = sscan::days_since_epoch(1994, 6, 15);
    return {.quantity = {10, 10, 10, 10, 10},
            .price = {1, 10, 100, 1000, 10000},
            .discount = {6, 6, 6, 6, 6},
            .shipdate = {day, day, day, day, day},
            .region = {0, 1, 2, 3, 4}};
}

// Every test runs once for each version of the shared scan.
class SharedScan : public testing::TestWithParam<decltype(&sscan::shared_scan)> {
protected:
    static auto scan(const sscan::Lineitem& table, const std::vector<sscan::AgentQuery>& agents) {
        return GetParam()(table.view(), agents);
    }

    static void expect_answers(const std::vector<sscan::AgentQuery>& agents,
                               const Answers& expected) {
        const auto answers = scan(one_row_per_region(), agents);
        ASSERT_TRUE(answers) << answers.error();
        EXPECT_EQ(*answers, expected);
    }
};

INSTANTIATE_TEST_SUITE_P(PartA, SharedScan, testing::Values(&sscan::shared_scan));
INSTANTIATE_TEST_SUITE_P(PartB, SharedScan, testing::Values(&sscan::shared_scan_lookup));

}  // namespace

TEST_P(SharedScan, NoAgentsGivesNoAnswers) { expect_answers({}, {}); }

TEST_P(SharedScan, EmptyTableGivesZeros) {
    const auto answers = scan({}, std::vector<sscan::AgentQuery>(2));
    ASSERT_TRUE(answers) << answers.error();
    EXPECT_EQ(*answers, (Answers{0, 0}));
}

TEST_P(SharedScan, AgentWithNoPermissionsSeesNothing) {
    expect_answers({{.filter = {}, .allowed_regions = 0}}, {0});
}

TEST_P(SharedScan, KeepsPermissionsApart) {
    expect_answers({{.filter = {}, .allowed_regions = 0b00101},
                    {.filter = {}, .allowed_regions = 0},
                    {.filter = {}, .allowed_regions = kAllRegions},
                    {.filter = {}, .allowed_regions = 0b10000}},
                   {606, 0, 66666, 60000});
}

TEST_P(SharedScan, KeepsFiltersApart) {
    expect_answers({{.filter = {.quantity_below = 5}, .allowed_regions = kAllRegions},
                    {.filter = {}, .allowed_regions = kAllRegions}},
                   {0, 66666});
}

// Only the last agent may see anything, so this fails if high bits are mishandled.
TEST_P(SharedScan, HandlesAgent63) {
    std::vector<sscan::AgentQuery> agents(64);
    agents[63].allowed_regions = kAllRegions;
    Answers expected(64);
    expected[63] = 66666;
    expect_answers(agents, expected);
}

TEST_P(SharedScan, DoesNotOverflow32Bits) {
    auto table = one_row_per_region();
    table.price[0] = 2'000'000'000;
    const std::vector<sscan::AgentQuery> agents{{.filter = {}, .allowed_regions = 0b00001}};
    const auto answers = scan(table, agents);
    ASSERT_TRUE(answers) << answers.error();
    EXPECT_EQ(*answers, Answers{12'000'000'000});
}

TEST_P(SharedScan, RejectsTooManyAgents) {
    const auto table = one_row_per_region();
    EXPECT_FALSE(scan(table, std::vector<sscan::AgentQuery>(65)));
}

TEST_P(SharedScan, MatchesDuckDBForAllAgents) {
    const auto dir = std::filesystem::path(SSCAN_DATA_DIR) / "sf0.01";
    const auto table = sscan::load_lineitem(dir);
    ASSERT_TRUE(table) << table.error();
    const auto workload = sscan::load_workload(dir);
    ASSERT_TRUE(workload) << workload.error();

    const auto answers = scan(*table, workload->agents);
    ASSERT_TRUE(answers) << answers.error();
    EXPECT_EQ(*answers, workload->expected);
}
