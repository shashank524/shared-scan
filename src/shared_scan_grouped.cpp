#include "agent_masks.hpp"
#include "sscan/agents.hpp"
#include "sscan/shared_scan.hpp"

#include <bit>
#include <cstdint>
#include <vector>

namespace {
void fill_totals(std::vector<std::int64_t> &totals, std::uint64_t mask,
                 const std::int64_t revenue) {

    while (mask != 0) {
        const std::size_t k = static_cast<std::size_t>(std::countr_zero(mask));
        totals[k] += revenue;
        mask &= mask - 1;
    }
}

constexpr auto N_SLOT_BITS = 16;
constexpr std::size_t N_SLOTS = 1 << N_SLOT_BITS;
constexpr auto ODD_MULTIPLIER = 0x9E3779B97F4A7C15;
constexpr auto N_BIT_SHIFTS = 64 - N_SLOT_BITS;

std::size_t hash(const std::uint64_t mask) {
    std::uint64_t product = mask * ODD_MULTIPLIER;
    return static_cast<std::size_t>(product >> N_BIT_SHIFTS);
}

} // namespace

namespace sscan {

std::expected<std::vector<std::int64_t>, std::string>
shared_scan_grouped(const LineitemView &table,
                    std::span<const AgentQuery> agents) {
    if (agents.size() > kMaxSharedAgents) {
        return std::unexpected(
            "shared_scan_grouped supports at most 64 agents");
    }
    std::vector<std::uint64_t> owners(N_SLOTS);
    std::vector<std::int64_t> sums(N_SLOTS);

    std::vector<std::int64_t> totals(agents.size(), 0);

    if (table.rows() == 0) {
        return totals;
    }

    const AgentMasks masks = build_agent_masks(table, agents);

    for (std::size_t i = 0; i < table.rows(); ++i) {
        const std::int64_t revenue =
            static_cast<std::int64_t>(table.price[i]) * table.discount[i];
        const std::uint64_t mask = masks.for_row(table, i);

        std::size_t idx = hash(mask);
        // Another mask holds this slot. Hand its total to its own agents before
        // taking over, so masks can share slots without their totals mixing.
        if (owners[idx] != mask) {
            fill_totals(totals, owners[idx], sums[idx]);
            owners[idx] = mask;
            sums[idx] = 0;
        }
        sums[idx] += revenue;
    }

    for (std::size_t i = 0; i < N_SLOTS; ++i) {
        if (owners[i] == 0) {
            continue;
        }
        fill_totals(totals, owners[i], sums[i]);
    }
    return totals;
}

} // namespace sscan
