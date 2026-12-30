#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <vector>

#include "sscan/agents.hpp"

namespace sscan {

// A fixed set of agents and the answers DuckDB gave for them, in the same order.
struct Workload {
    std::vector<AgentQuery> agents;
    std::vector<std::int64_t> expected;
};

// Reads agents.txt, written by scripts/generate_data.py.
std::expected<Workload, std::string> load_workload(const std::filesystem::path& dir);

}  // namespace sscan
