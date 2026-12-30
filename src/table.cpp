#include "sscan/table.hpp"

#include <fstream>
#include <system_error>
#include <utility>

namespace sscan {
namespace {

std::expected<std::vector<std::int32_t>, std::string> load_column(
    const std::filesystem::path& path) {
    std::error_code ec;
    const auto bytes = std::filesystem::file_size(path, ec);
    if (ec) {
        return std::unexpected("cannot open " + path.string() + ": " + ec.message());
    }
    if (bytes % sizeof(std::int32_t) != 0) {
        return std::unexpected(path.string() + " is not a whole number of int32 values");
    }

    std::vector<std::int32_t> column(bytes / sizeof(std::int32_t));
    std::ifstream in(path, std::ios::binary);
    in.read(reinterpret_cast<char*>(column.data()), static_cast<std::streamsize>(bytes));
    if (!in) {
        return std::unexpected("failed to read " + path.string());
    }
    return column;
}

}  // namespace

std::expected<Lineitem, std::string> load_lineitem(const std::filesystem::path& dir) {
    Lineitem table;
    const std::pair<const char*, std::vector<std::int32_t>*> columns[] = {
        {"quantity.bin", &table.quantity}, {"price.bin", &table.price},
        {"discount.bin", &table.discount}, {"shipdate.bin", &table.shipdate},
        {"region.bin", &table.region},
    };

    for (const auto& [file, destination] : columns) {
        auto column = load_column(dir / file);
        if (!column) {
            return std::unexpected(column.error());
        }
        *destination = std::move(*column);
        if (destination->size() != table.quantity.size()) {
            return std::unexpected(std::string(file) + " has a different row count from quantity.bin");
        }
    }
    return table;
}

}  // namespace sscan
