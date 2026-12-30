#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <vector>

#include "sscan/agents.hpp"
#include "sscan/workload.hpp"

namespace {

using Answers = std::vector<std::int64_t>;

constexpr std::uint32_t kAllRegions = 0b11111;

// Five rows that all pass the default filter, one per region.
// Their revenues are 6, 60, 600, 6000 and 60000, so any mix-up is easy to spot.
sscan::Lineitem one_row_per_region() {
    const auto day = sscan::days_since_epoch(1994, 6, 15);
    return {.quantity = {10, 10, 10, 10, 10},
            .price = {1, 10, 100, 1000, 10000},
            .discount = {6, 6, 6, 6, 6},
            .shipdate = {day, day, day, day, day},
            .region = {0, 1, 2, 3, 4}};
}

Answers run(const sscan::Lineitem& table, const std::vector<sscan::AgentQuery>& agents) {
    return sscan::separate_scans(table.view(), agents);
}

}  // namespace

TEST(SeparateScans, NoAgentsGivesNoAnswers) { EXPECT_EQ(run(one_row_per_region(), {}), Answers{}); }

TEST(SeparateScans, AgentWithNoPermissionsSeesNothing) {
    EXPECT_EQ(run(one_row_per_region(), {{.filter = {}, .allowed_regions = 0}}), Answers{0});
}

TEST(SeparateScans, AgentSeesOnlyItsRegions) {
    EXPECT_EQ(run(one_row_per_region(), {{.filter = {}, .allowed_regions = 0b00001}}), Answers{6});
    EXPECT_EQ(run(one_row_per_region(), {{.filter = {}, .allowed_regions = 0b10000}}),
              Answers{60000});
    EXPECT_EQ(run(one_row_per_region(), {{.filter = {}, .allowed_regions = 0b00101}}),
              Answers{606});
}

TEST(SeparateScans, KeepsAgentsApartAndInOrder) {
    EXPECT_EQ(run(one_row_per_region(), {{.filter = {}, .allowed_regions = 0b00010},
                                         {.filter = {}, .allowed_regions = kAllRegions},
                                         {.filter = {}, .allowed_regions = 0b00001}}),
              (Answers{60, 66666, 6}));
}

TEST(SeparateScans, UsesEachAgentsOwnFilter) {
    EXPECT_EQ(run(one_row_per_region(),
                  {{.filter = {.quantity_below = 5}, .allowed_regions = kAllRegions},
                   {.filter = {}, .allowed_regions = kAllRegions}}),
              (Answers{0, 66666}));
}

TEST(SeparateScans, MatchesDuckDBForAllAgents) {
    const auto dir = std::filesystem::path(SSCAN_DATA_DIR) / "sf0.01";
    const auto table = sscan::load_lineitem(dir);
    ASSERT_TRUE(table) << table.error();
    const auto workload = sscan::load_workload(dir);
    ASSERT_TRUE(workload) << workload.error();
    ASSERT_EQ(workload->agents.size(), 64u);
    EXPECT_EQ(sscan::separate_scans(table->view(), workload->agents), workload->expected);
}
