#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace sscan {

// A read-only look at the table. It owns nothing: each span is just a pointer
// and a length, so passing a LineitemView around never copies column data.
// It must not outlive the Lineitem it came from.
struct LineitemView {
    std::span<const std::int32_t> quantity;  // whole units, 1..50
    std::span<const std::int32_t> price;     // cents
    std::span<const std::int32_t> discount;  // hundredths: 5 means 0.05
    std::span<const std::int32_t> shipdate;  // days since 1970-01-01
    std::span<const std::int32_t> region;    // supplier's region, 0..4 (used for permissions later)

    std::size_t rows() const { return quantity.size(); }
};

// Owns the columns. Row i of the table is element i of every vector.
struct Lineitem {
    std::vector<std::int32_t> quantity;
    std::vector<std::int32_t> price;
    std::vector<std::int32_t> discount;
    std::vector<std::int32_t> shipdate;
    std::vector<std::int32_t> region;

    LineitemView view() const { return {quantity, price, discount, shipdate, region}; }
};

// Loads the columns written by scripts/generate_data.py.
// Returns the table, or a message explaining what went wrong.
std::expected<Lineitem, std::string> load_lineitem(const std::filesystem::path& dir);

}  // namespace sscan
