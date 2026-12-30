#pragma once

#include <chrono>
#include <cstdint>

#include "sscan/table.hpp"

namespace sscan {

constexpr std::int32_t days_since_epoch(int year, unsigned month, unsigned day) {
    const std::chrono::sys_days date =
        std::chrono::year{year} / std::chrono::month{month} / std::chrono::day{day};
    return static_cast<std::int32_t>(date.time_since_epoch().count());
}

// The filter values from TPC-H Q6. Mind which bounds are inclusive.
struct Q6Params {
    std::int32_t shipdate_from = days_since_epoch(1994, 1, 1);   // shipdate >= this
    std::int32_t shipdate_until = days_since_epoch(1995, 1, 1);  // shipdate <  this
    std::int32_t discount_min = 5;                               // discount >= this
    std::int32_t discount_max = 7;                               // discount <= this
    std::int32_t quantity_below = 24;                            // quantity <  this
};

// Sum of price * discount over the rows that pass every filter.
// Cents times hundredths, so divide by 10,000 to get dollars.
std::int64_t q6_scalar(const LineitemView& table, const Q6Params& params);

}  // namespace sscan
