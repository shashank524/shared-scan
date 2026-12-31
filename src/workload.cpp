#include "sscan/workload.hpp"

#include <fstream>

namespace sscan {

std::expected<Workload, std::string> load_workload(const std::filesystem::path& dir,
                                                  const std::string& file) {
    const auto path = dir / file;
    std::ifstream in(path);
    if (!in) {
        return std::unexpected("cannot open " + path.string());
    }

    Workload workload;
    AgentQuery agent;
    std::int64_t expected = 0;
    while (in >> agent.filter.shipdate_from >> agent.filter.shipdate_until >>
           agent.filter.discount_min >> agent.filter.discount_max >>
           agent.filter.quantity_below >> agent.allowed_regions >> expected) {
        workload.agents.push_back(agent);
        workload.expected.push_back(expected);
    }
    if (!in.eof() || workload.agents.empty()) {
        return std::unexpected(path.string() + " is empty or malformed");
    }
    return workload;
}

}  // namespace sscan
