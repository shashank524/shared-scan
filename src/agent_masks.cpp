#include "agent_masks.hpp"

#include <algorithm>
#include <utility>

namespace sscan {

AgentMasks build_agent_masks(const LineitemView &table,
                             std::span<const AgentQuery> agents) {
    const std::size_t discount_min = 0;
    const std::size_t discount_max =
        static_cast<std::size_t>(std::ranges::max(table.discount));

    const std::size_t region_min =
        static_cast<std::size_t>(std::ranges::min(table.region));
    const std::size_t region_max =
        static_cast<std::size_t>(std::ranges::max(table.region));

    const std::size_t shipdate_min =
        static_cast<std::size_t>(std::ranges::min(table.shipdate));
    const std::size_t shipdate_max =
        static_cast<std::size_t>(std::ranges::max(table.shipdate));

    const std::size_t quantity_min =
        static_cast<std::size_t>(std::ranges::min(table.quantity));
    const std::size_t quantity_max =
        static_cast<std::size_t>(std::ranges::max(table.quantity));

    std::vector<std::uint64_t> discount_masks((discount_max - discount_min) + 1,
                                              0u);
    std::vector<std::uint64_t> region_masks((region_max - region_min) + 1, 0u);
    std::vector<std::uint64_t> shipdate_masks((shipdate_max - shipdate_min) + 1,
                                              0u);
    std::vector<std::uint64_t> quantity_masks((quantity_max - quantity_min) + 1,
                                              0u);

    // Visit every slot and ask whether agent k accepts it. Looping over the
    // agent's own range instead could write outside the table.
    for (std::size_t k = 0; k < agents.size(); ++k) {
        const AgentQuery &agent = agents[k];
        const Q6Params &filter = agent.filter;
        const std::uint64_t agent_bit = std::uint64_t{1} << k;

        for (std::size_t slot = 0; slot < discount_masks.size(); ++slot) {
            const auto discount =
                static_cast<std::int32_t>(discount_min + slot);
            if (discount >= filter.discount_min &&
                discount <= filter.discount_max) {
                discount_masks[slot] |= agent_bit;
            }
        }
        for (std::size_t slot = 0; slot < quantity_masks.size(); ++slot) {
            const auto quantity =
                static_cast<std::int32_t>(quantity_min + slot);
            if (quantity < filter.quantity_below) {
                quantity_masks[slot] |= agent_bit;
            }
        }
        for (std::size_t slot = 0; slot < shipdate_masks.size(); ++slot) {
            const auto shipdate =
                static_cast<std::int32_t>(shipdate_min + slot);
            if (shipdate >= filter.shipdate_from &&
                shipdate < filter.shipdate_until) {
                shipdate_masks[slot] |= agent_bit;
            }
        }
        for (std::size_t slot = 0; slot < region_masks.size(); ++slot) {
            const std::size_t region = region_min + slot;
            if ((agent.allowed_regions & (1u << region)) != 0) {
                region_masks[slot] |= agent_bit;
            }
        }
    }

    return {.discount_min = discount_min,
            .quantity_min = quantity_min,
            .shipdate_min = shipdate_min,
            .region_min = region_min,
            .discount = std::move(discount_masks),
            .quantity = std::move(quantity_masks),
            .shipdate = std::move(shipdate_masks),
            .region = std::move(region_masks)};
}

} // namespace sscan
