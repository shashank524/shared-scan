#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>

#include "sscan/q6.hpp"

namespace {

using sscan::days_since_epoch;

// A one-row table that passes every Q6 filter. Each test changes one thing.
sscan::Lineitem matching_row() {
    return {.quantity = {10},
            .price = {1000},
            .discount = {6},
            .shipdate = {days_since_epoch(1994, 6, 15)},
            .region = {0}};
}

std::int64_t run(const sscan::Lineitem& table, const sscan::Q6Params& params = {}) {
    return sscan::q6_scalar(table.view(), params);
}

}  // namespace

TEST(Q6, EmptyTableIsZero) { EXPECT_EQ(run({}), 0); }

TEST(Q6, CountsAMatchingRow) { EXPECT_EQ(run(matching_row()), 6000); }

TEST(Q6, AddsUpOnlyMatchingRows) {
    const auto day = days_since_epoch(1994, 6, 15);
    const sscan::Lineitem table{.quantity = {10, 40, 10},
                                .price = {1000, 1000, 500},
                                .discount = {6, 6, 5},
                                .shipdate = {day, day, day},
                                .region = {0, 0, 0}};
    EXPECT_EQ(run(table), 1000 * 6 + 500 * 5);
}

TEST(Q6, ShipdateIncludesStartAndExcludesEnd) {
    auto table = matching_row();
    table.shipdate = {days_since_epoch(1993, 12, 31)};
    EXPECT_EQ(run(table), 0);
    table.shipdate = {days_since_epoch(1994, 1, 1)};
    EXPECT_EQ(run(table), 6000);
    table.shipdate = {days_since_epoch(1994, 12, 31)};
    EXPECT_EQ(run(table), 6000);
    table.shipdate = {days_since_epoch(1995, 1, 1)};
    EXPECT_EQ(run(table), 0);
}

TEST(Q6, DiscountIncludesBothEnds) {
    auto table = matching_row();
    table.discount = {4};
    EXPECT_EQ(run(table), 0);
    table.discount = {5};
    EXPECT_EQ(run(table), 5000);
    table.discount = {7};
    EXPECT_EQ(run(table), 7000);
    table.discount = {8};
    EXPECT_EQ(run(table), 0);
}

TEST(Q6, QuantityExcludesTheLimit) {
    auto table = matching_row();
    table.quantity = {23};
    EXPECT_EQ(run(table), 6000);
    table.quantity = {24};
    EXPECT_EQ(run(table), 0);
}

TEST(Q6, DoesNotOverflow32Bits) {
    auto table = matching_row();
    table.price = {2'000'000'000};
    EXPECT_EQ(run(table), 12'000'000'000);
}

TEST(Q6, UsesTheParamsItIsGiven) {
    EXPECT_EQ(run(matching_row(), {.quantity_below = 5}), 0);
}

TEST(Q6, MatchesDuckDB) {
    const auto dir = std::filesystem::path(SSCAN_DATA_DIR) / "sf0.01";
    const auto table = sscan::load_lineitem(dir);
    ASSERT_TRUE(table) << table.error() << "\nRun: uv run scripts/generate_data.py --sf 0.01";

    std::int64_t expected = 0;
    std::ifstream in(dir / "q6_expected.txt");
    ASSERT_TRUE(in >> expected) << "cannot read q6_expected.txt";
    EXPECT_EQ(run(*table), expected);
}
