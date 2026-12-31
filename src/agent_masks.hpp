#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "sscan/agents.hpp"
#include "sscan/table.hpp"

namespace sscan {

// One table per column. Each entry is a mask of the agents that accept one value,
// starting from the column's smallest value. Shared by the lookup and grouped scans.
struct AgentMasks {
    std::size_t discount_min = 0;
    std::size_t quantity_min = 0;
    std::size_t shipdate_min = 0;
    std::size_t region_min = 0;

    std::vector<std::uint64_t> discount;
    std::vector<std::uint64_t> quantity;
    std::vector<std::uint64_t> shipdate;
    std::vector<std::uint64_t> region;

    // The agents that asked for row i and may see it: four lookups and three ANDs.
    std::uint64_t for_row(const LineitemView &table, std::size_t i) const {
        return discount[static_cast<std::size_t>(table.discount[i]) - discount_min] &
               shipdate[static_cast<std::size_t>(table.shipdate[i]) - shipdate_min] &
               quantity[static_cast<std::size_t>(table.quantity[i]) - quantity_min] &
               region[static_cast<std::size_t>(table.region[i]) - region_min];
    }
};

// Needs at least one row and at most 64 agents.
AgentMasks build_agent_masks(const LineitemView &table,
                             std::span<const AgentQuery> agents);

} // namespace sscan
