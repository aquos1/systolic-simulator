#include "sim/config.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace sim {
namespace {

bool parse_int(const std::string& text, int& out) {
  if (text.empty()) {
    return false;
  }
  char* end = nullptr;
  const long value = std::strtol(text.c_str(), &end, 10);
  if (end == text.c_str() || *end != '\0') {
    return false;
  }
  out = static_cast<int>(value);
  return true;
}

bool parse_double(const std::string& text, double& out) {
  if (text.empty()) {
    return false;
  }
  char* end = nullptr;
  const double value = std::strtod(text.c_str(), &end);
  if (end == text.c_str() || *end != '\0') {
    return false;
  }
  out = value;
  return true;
}

bool needs_value(int i, int argc) { return i + 1 < argc; }

}  // namespace

std::string validate_config(const SimConfig& config) {
  if (config.m <= 0 || config.k <= 0 || config.n <= 0) {
    return "m, k, and n must be positive";
  }
  if (config.m % kTileDim != 0 || config.k % kTileDim != 0 ||
      config.n % kTileDim != 0) {
    return "m, k, and n must be multiples of 8";
  }
  if (config.dram_latency <= 0) {
    return "dram-latency must be positive";
  }
  if (config.dram_bw_bytes_per_tick <= 0) {
    return "dram-bw must be positive";
  }
  if (config.abs_tol < 0.0) {
    return "abs-tol must be non-negative";
  }
  if (config.trace_path.empty()) {
    return "trace path must be non-empty";
  }
  return {};
}

void print_help(std::ostream& out) {
  out << "Usage: sim_npu [flags]\n"
      << "  --m <int>              rows of A / C (multiple of 8, default 64)\n"
      << "  --k <int>              cols of A / rows of B (multiple of 8, default 64)\n"
      << "  --n <int>              cols of B / C (multiple of 8, default 64)\n"
      << "  --dram-latency <int>   fixed DRAM latency ticks (default 20)\n"
      << "  --dram-bw <int>        DRAM bytes per tick (default 64)\n"
      << "  --double-buffer        enable two SRAM banks (default)\n"
      << "  --no-double-buffer     use a single SRAM bank\n"
      << "  --trace <path>         Chrome/Perfetto JSON path (default out.json)\n"
      << "  --abs-tol <float>      golden check absolute tolerance (default 1e-3)\n"
      << "  --help                 show this message\n";
}

ParseResult parse_cli(int argc, char** argv) {
  ParseResult result;
  result.config = SimConfig{};

  for (int i = 1; i < argc; ++i) {
    const std::string flag = argv[i];
    if (flag == "--help" || flag == "-h") {
      result.ok = true;
      result.help = true;
      return result;
    }
    if (flag == "--double-buffer") {
      result.config.double_buffer = true;
      continue;
    }
    if (flag == "--no-double-buffer") {
      result.config.double_buffer = false;
      continue;
    }

    auto take_value = [&](const char* name) -> const char* {
      if (!needs_value(i, argc)) {
        result.error = std::string("missing value for ") + name;
        return nullptr;
      }
      return argv[++i];
    };

    if (flag == "--m" || flag == "--k" || flag == "--n" ||
        flag == "--dram-latency" || flag == "--dram-bw") {
      const char* raw = take_value(flag.c_str());
      if (raw == nullptr) {
        return result;
      }
      int value = 0;
      if (!parse_int(raw, value)) {
        result.error = "invalid integer for " + flag;
        return result;
      }
      if (flag == "--m") {
        result.config.m = value;
      } else if (flag == "--k") {
        result.config.k = value;
      } else if (flag == "--n") {
        result.config.n = value;
      } else if (flag == "--dram-latency") {
        result.config.dram_latency = value;
      } else {
        result.config.dram_bw_bytes_per_tick = value;
      }
      continue;
    }

    if (flag == "--abs-tol") {
      const char* raw = take_value("--abs-tol");
      if (raw == nullptr) {
        return result;
      }
      if (!parse_double(raw, result.config.abs_tol)) {
        result.error = "invalid float for --abs-tol";
        return result;
      }
      continue;
    }

    if (flag == "--trace") {
      const char* raw = take_value("--trace");
      if (raw == nullptr) {
        return result;
      }
      result.config.trace_path = raw;
      continue;
    }

    result.error = "unknown flag: " + flag;
    return result;
  }

  result.error = validate_config(result.config);
  result.ok = result.error.empty();
  return result;
}

}  // namespace sim
