#include "sim/config.hpp"
#include "sim/invariants.hpp"
#include "sim/matrix.hpp"
#include "sim/report.hpp"
#include "sim/state.hpp"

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
    sim::assert_tick_invariants(state);

    sim::print_config_summary(state.config, std::cout);
    std::cout << "Tick loop:      not implemented yet\n";
    std::cout << "Trace path:     " << state.config.trace_path << "\n";
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "error: " << ex.what() << "\n";
    return 1;
  }
}
