#include "sscan/agents.hpp"

#include <cstddef>
#include <cstdint>

namespace sscan {

// Answers one agent with a full scan. The region check comes last on purpose:
// checking it first made this loop about 2.5x slower, probably because the CPU
// can't predict it well.
static std::int64_t get_total(const LineitemView &table,
                              const AgentQuery &agent) {
    std::int64_t total = 0;
    const Q6Params &params = agent.filter;

    for (std::size_t i = 0; i < table.rows(); ++i) {
        const std::int32_t region = table.region[i];
        const std::int32_t shipdate = table.shipdate[i];
        const std::int32_t discount = table.discount[i];
        if (shipdate >= params.shipdate_from &&
            shipdate < params.shipdate_until &&
            discount >= params.discount_min &&
            discount <= params.discount_max &&
            table.quantity[i] < params.quantity_below &&
            (agent.allowed_regions & (1u << region)) != 0) {
            total += static_cast<std::int64_t>(table.price[i]) * discount;
        }
    }
    return total;
}

std::vector<std::int64_t>
separate_scans(const LineitemView &table, std::span<const AgentQuery> agents) {
    std::vector<std::int64_t> agent_totals;
    agent_totals.reserve(agents.size());
    for (const AgentQuery &agent : agents) {
        agent_totals.push_back(get_total(table, agent));
    }
    return agent_totals;
}

} // namespace sscan
