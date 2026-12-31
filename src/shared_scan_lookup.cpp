#include "agent_masks.hpp"
#include "sscan/agents.hpp"
#include "sscan/shared_scan.hpp"

#include <bit>
#include <cstdint>
#include <vector>

namespace sscan {

// Builds one table per column before the scan. Each entry is a mask of
// the agents that accept one value. A row then needs four lookups and three ANDs to find its
// agents, however many agents there are.
std::expected<std::vector<std::int64_t>, std::string>
shared_scan_lookup(const LineitemView &table,
                   std::span<const AgentQuery> agents) {
    if (agents.size() > kMaxSharedAgents) {
        return std::unexpected("shared_scan_lookup supports at most 64 agents");
    }

    std::vector<std::int64_t> totals(agents.size(), 0);
    if (table.rows() == 0) {
        return totals;
    }

    const AgentMasks masks = build_agent_masks(table, agents);

    for (std::size_t i = 0; i < table.rows(); ++i) {
        const std::int64_t revenue =
            static_cast<std::int64_t>(table.price[i]) * table.discount[i];
        std::uint64_t mask = masks.for_row(table, i);
        while (mask != 0) {
            const std::size_t k =
                static_cast<std::size_t>(std::countr_zero(mask));
            totals[k] += revenue;
            mask &= mask - 1;
        }
    }

    return totals;
}

} // namespace sscan
