#include <gtest/gtest.h>

#include <filesystem>

#include "sscan/table.hpp"

TEST(LoadLineitem, LoadsEveryColumn) {
    const auto table = sscan::load_lineitem(std::filesystem::path(SSCAN_DATA_DIR) / "sf0.01");
    ASSERT_TRUE(table) << table.error() << "\nRun: uv run scripts/generate_data.py --sf 0.01";
    const auto view = table->view();
    EXPECT_EQ(view.rows(), 60'175u);
    EXPECT_EQ(view.region.size(), view.rows());
}

TEST(LoadLineitem, ReportsMissingFiles) {
    const auto table = sscan::load_lineitem("/no/such/directory");
    ASSERT_FALSE(table);
    EXPECT_NE(table.error().find("quantity.bin"), std::string::npos);
}
