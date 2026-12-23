#include "test_harness.hpp"

#include "sim/config.hpp"

#include <string>
#include <vector>

namespace {

sim::ParseResult parse(const std::vector<std::string>& args) {
  std::vector<char*> argv;
  std::string exe = "sim_npu";
  argv.push_back(exe.data());
  std::vector<std::string> storage = args;
  for (std::string& arg : storage) {
    argv.push_back(arg.data());
  }
  return sim::parse_cli(static_cast<int>(argv.size()), argv.data());
}

}  // namespace

void test_config() {
  {
    const sim::ParseResult parsed = parse({});
    CHECK(parsed.ok);
    CHECK(parsed.config.m == 64);
    CHECK(parsed.config.k == 64);
    CHECK(parsed.config.n == 64);
    CHECK(parsed.config.dram_latency == 20);
    CHECK(parsed.config.dram_bw_bytes_per_tick == 64);
    CHECK(parsed.config.double_buffer);
    CHECK(parsed.config.trace_path == "out.json");
  }

  {
    const sim::ParseResult parsed =
        parse({"--m", "32", "--k", "16", "--n", "8", "--dram-latency", "7",
               "--dram-bw", "32", "--no-double-buffer", "--trace", "run.json",
               "--abs-tol", "0.01"});
    CHECK(parsed.ok);
    CHECK(parsed.config.m == 32);
    CHECK(parsed.config.k == 16);
    CHECK(parsed.config.n == 8);
    CHECK(parsed.config.dram_latency == 7);
    CHECK(parsed.config.dram_bw_bytes_per_tick == 32);
    CHECK(!parsed.config.double_buffer);
    CHECK(parsed.config.trace_path == "run.json");
    CHECK(parsed.config.abs_tol == 0.01);
  }

  {
    const sim::ParseResult parsed = parse({"--m", "60"});
    CHECK(!parsed.ok);
    CHECK(parsed.error.find("multiples of 8") != std::string::npos);
  }

  {
    const sim::ParseResult parsed = parse({"--unknown"});
    CHECK(!parsed.ok);
  }
}
