#pragma once

#include "sim/types.hpp"

#include <iosfwd>

namespace sim {

void print_config_summary(const SimConfig& config, std::ostream& out);
void print_report(const SimConfig& config, const Stats& stats,
                  const CheckResult& check, std::ostream& out);

}  // namespace sim
