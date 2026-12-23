#include "test_harness.hpp"

#include "sim/invariants.hpp"
#include "sim/matrix.hpp"
#include "sim/state.hpp"

namespace {

sim::SimState fresh_state() {
  sim::SimConfig config;
  config.m = 16;
  config.k = 16;
  config.n = 16;
  sim::Matrix a = sim::make_matrix(config.m, config.k);
  sim::Matrix b = sim::make_matrix(config.k, config.n);
  sim::fill_deterministic(a, b);
  return sim::make_state(config, a, b);
}

}  // namespace

void test_invariants() {
  {
    const sim::SimState state = fresh_state();
    const sim::InvariantResult result = sim::check_tick_invariants(state);
    CHECK(result.ok);
  }

  {
    sim::SimState state = fresh_state();
    state.dma.busy = true;
    state.dma.target_buf_id = 0;
    state.dma.ticks_left = 4;
    state.banks[0].state = sim::BankState::COMPUTING;
    state.grid.busy = true;
    state.grid.active_buf_id = 0;
    const sim::InvariantResult result = sim::check_tick_invariants(state);
    CHECK(!result.ok);
  }

  {
    sim::SimState state = fresh_state();
    state.dma.busy = true;
    state.dma.target_buf_id = 1;
    state.dma.ticks_left = 3;
    state.banks[1].state = sim::BankState::LOADING;
    state.grid.busy = true;
    state.grid.active_buf_id = 1;
    state.banks[1].state = sim::BankState::COMPUTING;
    const sim::InvariantResult result = sim::check_tick_invariants(state);
    CHECK(!result.ok);
  }

  {
    sim::SimState state = fresh_state();
    state.dma.ticks_left = -1;
    const sim::InvariantResult result = sim::check_tick_invariants(state);
    CHECK(!result.ok);
  }
}
