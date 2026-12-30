#include "sscan/shared_scan.hpp"
#include "sscan/agents.hpp"

#include <bit>

namespace sscan {

// Reads the table once, but still checks every agent on every row. Kept as the
// middle step between separate_scans and shared_scan_lookup.
std::expected<std::vector<std::int64_t>, std::string>
shared_scan(const LineitemView &table, std::span<const AgentQuery> agents) {
    // Shifting by 64 or more is undefined, so refuse instead of mixing agents up.
    if (agents.size() > kMaxSharedAgents) {
        return std::unexpected("shared_scan supports at most 64 agents");
    }

    std::vector<std::int64_t> totals(agents.size(), 0);

    for (std::size_t i = 0; i < table.rows(); ++i) {
        std::uint64_t mask = 0; // bit k is set if agent k gets this row
        const std::int32_t region = table.region[i];
        const std::int32_t shipdate = table.shipdate[i];
        const std::int32_t discount = table.discount[i];
        const std::int64_t revenue =
            static_cast<std::int64_t>(table.price[i]) * discount;
        for (std::size_t k = 0; k < agents.size(); ++k) {
            const AgentQuery &agent = agents[k];
            if (shipdate >= agent.filter.shipdate_from &&
                shipdate < agent.filter.shipdate_until &&
                discount >= agent.filter.discount_min &&
                discount <= agent.filter.discount_max &&
                table.quantity[i] < agent.filter.quantity_below &&
                (agent.allowed_regions & (1u << region)) != 0) {
                mask |= std::uint64_t{1} << k;
            }
        }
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
