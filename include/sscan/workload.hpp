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

// Reads one of the agent files written by scripts/generate_data.py.
std::expected<Workload, std::string> load_workload(
    const std::filesystem::path& dir, const std::string& file = "agents.txt");

}  // namespace sscan
