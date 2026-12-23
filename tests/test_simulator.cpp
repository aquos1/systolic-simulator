#include "test_harness.hpp"

#include "sim/invariants.hpp"
#include "sim/matrix.hpp"
#include "sim/simulator.hpp"
#include "sim/state.hpp"
#include "sim/trace.hpp"

namespace {

struct Run {
  sim::SimState state;
  sim::SimResult result;
};

Run run_config(sim::SimConfig config) {
  sim::Matrix a = sim::make_matrix(config.m, config.k);
  sim::Matrix b = sim::make_matrix(config.k, config.n);
  sim::fill_deterministic(a, b);
  Run run;
  run.state = sim::make_state(config, a, b);
  sim::TraceWriter trace;
  run.result = sim::run_simulation(run.state, trace);
  return run;
}

void check_oracle(const sim::Stats& stats, uint64_t total, uint64_t mac,
                  uint64_t drain, uint64_t dram, uint64_t sram) {
  CHECK(stats.total_cycles == total);
  CHECK(stats.active_mac_cycles == mac);
  CHECK(stats.drain_cycles == drain);
  CHECK(stats.stall_dram_wait == dram);
  CHECK(stats.stall_sram_full == sram);
  CHECK(stats.total_cycles == stats.active_mac_cycles + stats.drain_cycles +
                                 stats.stall_dram_wait +
                                 stats.stall_sram_full);
}

}  // namespace

void test_simulator() {
  {
    sim::SimConfig config;
    config.m = 8;
    config.k = 8;
    config.n = 8;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    CHECK(run.result.check.max_abs_err == 0.0f);
    check_oracle(run.result.stats, 44, 8, 8, 28, 0);
    CHECK(run.result.stats.bytes_from_dram == 512);
    const sim::InvariantResult finished =
        sim::check_finished_invariants(run.state, run.result.check);
    CHECK(finished.ok);
  }

  {
    sim::SimConfig config;
    config.m = 8;
    config.k = 16;
    config.n = 8;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    check_oracle(run.result.stats, 72, 16, 8, 48, 0);
  }

  {
    sim::SimConfig config;
    config.m = 8;
    config.k = 16;
    config.n = 8;
    config.double_buffer = false;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    check_oracle(run.result.stats, 80, 16, 8, 56, 0);
  }

  {
    sim::SimConfig config;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    CHECK(run.result.check.max_abs_err == 0.0f);
    check_oracle(run.result.stats, 14352, 4096, 512, 9744, 0);
    CHECK(run.result.stats.bytes_from_dram == 262144);
  }

  {
    sim::SimConfig config;
    config.double_buffer = false;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    check_oracle(run.result.stats, 18944, 4096, 512, 14336, 0);
    CHECK(run.result.stats.bytes_from_dram == 262144);
  }

  {
    sim::SimConfig config;
    config.m = 8;
    config.k = 24;
    config.n = 8;
    config.dram_latency = 1;
    config.dram_bw_bytes_per_tick = 512;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    CHECK(run.state.schedule.next_compute == run.state.schedule.total_tiles);
  }

  {
    sim::SimConfig config;
    config.m = 8;
    config.k = 24;
    config.n = 16;
    const Run run = run_config(config);
    CHECK(run.result.check.pass);
    CHECK(run.result.stats.stall_sram_full == 0);
  }
}
