#include "test_harness.hpp"

#include "sim/trace.hpp"

#include <string>

void test_trace() {
  sim::TraceWriter writer;
  writer.add_complete(sim::TraceTrack::Dma, "load", 0, 28);
  writer.begin_span(sim::TraceTrack::Mac, "tile", 28);
  writer.end_span(sim::TraceTrack::Mac, "tile", 36);
  writer.add_complete(sim::TraceTrack::Stall, "DRAM_WAIT", 10, 4);

  const std::string json = writer.to_json();
  CHECK(json.find("\"displayTimeUnit\":\"ns\"") != std::string::npos);
  CHECK(json.find("\"traceEvents\":[") != std::string::npos);
  CHECK(json.find("DMA") != std::string::npos);
  CHECK(json.find("MAC") != std::string::npos);
  CHECK(json.find("STALL") != std::string::npos);
  CHECK(json.find("\"ph\":\"X\"") != std::string::npos);
  CHECK(json.find("\"ph\":\"B\"") != std::string::npos);
  CHECK(json.find("\"ph\":\"E\"") != std::string::npos);
  CHECK(json.front() == '{');
  CHECK(json.back() == '}');
}
