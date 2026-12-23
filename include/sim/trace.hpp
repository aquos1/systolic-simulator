#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sim {

enum class TraceTrack { Dma = 1, Mac = 2, Stall = 3 };

struct TraceEvent {
  std::string name;
  std::string cat;
  std::string ph;
  int pid = 0;
  int tid = 0;
  int64_t ts = 0;
  int64_t dur = 0;
};

class TraceWriter {
 public:
  TraceWriter();

  void add_complete(TraceTrack track, const std::string& name, int64_t ts,
                    int64_t dur);
  void begin_span(TraceTrack track, const std::string& name, int64_t ts);
  void end_span(TraceTrack track, const std::string& name, int64_t ts);

  const std::vector<TraceEvent>& events() const { return events_; }
  std::string to_json() const;
  void write_file(const std::string& path) const;

 private:
  std::vector<TraceEvent> events_;
};

}  // namespace sim
