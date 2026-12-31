#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <vector>

#include "sscan/agents.hpp"
#include "sscan/table.hpp"

namespace sscan {

// A row's mask has one bit per agent, so one 64-bit integer covers 64 agents.
inline constexpr std::size_t kMaxSharedAgents = 64;

// Answers every agent in a single pass over the table.
// Element k of the result is the answer for agents[k], the same as separate_scans.
// Returns an error if there are more than kMaxSharedAgents agents.
std::expected<std::vector<std::int64_t>, std::string> shared_scan(
    const LineitemView& table, std::span<const AgentQuery> agents);

// The same answers and limits as shared_scan, but each row's mask comes from
// precomputed tables instead of a loop over the agents.
// Expects discount in 0..10, quantity in 0..50 and region in 0..4.
std::expected<std::vector<std::int64_t>, std::string> shared_scan_lookup(
    const LineitemView& table, std::span<const AgentQuery> agents);

// The same answers, limits and expected values as shared_scan_lookup, but adds each
// row once, to a running total for its mask. The totals are split among the agents
// afterwards.
std::expected<std::vector<std::int64_t>, std::string> shared_scan_grouped(
    const LineitemView& table, std::span<const AgentQuery> agents);

}  // namespace sscan
