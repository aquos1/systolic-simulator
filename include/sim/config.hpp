#pragma once

#include "sim/types.hpp"

#include <iosfwd>
#include <string>

namespace sim {

struct ParseResult {
  bool ok = false;
  bool help = false;
  SimConfig config;
  std::string error;
};

// Empty string means the config is valid.
std::string validate_config(const SimConfig& config);

ParseResult parse_cli(int argc, char** argv);
void print_help(std::ostream& out);

}  // namespace sim
