#pragma once

#include "sim/state.hpp"
#include "sim/trace.hpp"
#include "sim/types.hpp"

namespace sim {

// Runs the five-step tick loop until C is complete. Mutates state. Throws
// std::logic_error if a tick invariant fails or the loop does not terminate.
SimResult run_simulation(SimState& state, TraceWriter& trace);

}  // namespace sim
