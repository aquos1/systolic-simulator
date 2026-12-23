#pragma once

#include "sim/state.hpp"
#include "sim/types.hpp"

#include <string>

namespace sim {

struct InvariantResult {
  bool ok = true;
  std::string error;
};

InvariantResult check_tick_invariants(const SimState& state);
InvariantResult check_finished_invariants(const SimState& state,
                                          const CheckResult& check);
void assert_tick_invariants(const SimState& state);

}  // namespace sim
