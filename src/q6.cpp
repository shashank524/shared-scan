#include "sscan/q6.hpp"

#include <cstddef>
#include <cstdint>

namespace sscan {

std::int64_t q6_scalar(const LineitemView &table, const Q6Params &params) {
    std::int64_t total = 0;
    for (std::size_t i = 0; i < table.rows(); ++i) {
        const std::int32_t shipdate = table.shipdate[i];
        const std::int32_t discount = table.discount[i];
        if (shipdate >= params.shipdate_from && shipdate < params.shipdate_until &&
                discount >= params.discount_min && discount <= params.discount_max &&
                table.quantity[i] < params.quantity_below) {
            total += static_cast<std::int64_t>(table.price[i]) * discount;
        }
    }
    return total;
}

} // namespace sscan
