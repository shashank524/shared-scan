#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "sscan/q6.hpp"
#include "sscan/table.hpp"

namespace sscan {

// One agent's question, plus what that agent is allowed to see.
struct AgentQuery {
    Q6Params filter;

    // One bit per region. Bit r is 1 if the agent may see rows from region r.
    // Example: 0b00101 allows regions 0 and 2 only.
    std::uint32_t allowed_regions = 0;  // no access unless granted
};

// Answers each agent with its own full pass over the table.
// Element k of the result is the answer for agents[k].
std::vector<std::int64_t> separate_scans(const LineitemView& table,
                                         std::span<const AgentQuery> agents);

}  // namespace sscan
