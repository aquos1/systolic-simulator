#include "sim/config.hpp"
#include "sim/invariants.hpp"
#include "sim/matrix.hpp"
#include "sim/report.hpp"
#include "sim/simulator.hpp"
#include "sim/state.hpp"
#include "sim/trace.hpp"

#include <iostream>
#include <stdexcept>

int main(int argc, char** argv) {
  const sim::ParseResult parsed = sim::parse_cli(argc, argv);
  if (parsed.help) {
    sim::print_help(std::cout);
    return 0;
  }
  if (!parsed.ok) {
    std::cerr << "error: " << parsed.error << "\n";
    sim::print_help(std::cerr);
    return 1;
  }

  try {
    sim::Matrix a = sim::make_matrix(parsed.config.m, parsed.config.k);
    sim::Matrix b = sim::make_matrix(parsed.config.k, parsed.config.n);
    sim::fill_deterministic(a, b);
    sim::SimState state = sim::make_state(parsed.config, a, b);
    sim::TraceWriter trace;
    const sim::SimResult result = sim::run_simulation(state, trace);
    const sim::InvariantResult finished =
        sim::check_finished_invariants(state, result.check);
    trace.write_file(state.config.trace_path);
    sim::print_report(state.config, result.stats, result.check, std::cout);
    if (!finished.ok) {
      std::cerr << "error: " << finished.error << "\n";
      return 1;
    }
    return result.check.pass ? 0 : 1;
  } catch (const std::exception& ex) {
    std::cerr << "error: " << ex.what() << "\n";
    return 1;
  }
}
