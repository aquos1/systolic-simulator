#include "sim/report.hpp"

#include <iomanip>
#include <ostream>

namespace sim {

void print_config_summary(const SimConfig& config, std::ostream& out) {
  out << "Matrix: " << config.m << "x" << config.k << "x" << config.n
      << " | Double-buffer: " << (config.double_buffer ? "ON" : "OFF")
      << " | Grid: 8x8 (output-stationary)\n";
}

void print_report(const SimConfig& config, const Stats& stats,
                  const CheckResult& check, std::ostream& out) {
  print_config_summary(config, out);

  const double mac_pct =
      stats.total_cycles == 0
          ? 0.0
          : 100.0 * static_cast<double>(stats.active_mac_cycles) /
                static_cast<double>(stats.total_cycles);

  out << "Total cycles:   " << stats.total_cycles << "\n"
      << "Active MAC:     " << stats.active_mac_cycles << " (" << std::fixed
      << std::setprecision(1) << mac_pct << "%)\n"
      << "Drain cycles:   " << stats.drain_cycles << "\n"
      << "Stall DRAM:     " << stats.stall_dram_wait << "\n"
      << "Stall SRAM:     " << stats.stall_sram_full << "\n"
      << "Bytes from DMA: " << stats.bytes_from_dram << "\n"
      << "Golden check:   " << (check.pass ? "PASS" : "FAIL")
      << " (max_abs_err=" << std::setprecision(6) << check.max_abs_err << ")\n"
      << "Trace written:  " << config.trace_path << "\n";
}

}  // namespace sim
