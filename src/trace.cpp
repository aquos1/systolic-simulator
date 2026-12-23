#include "sim/trace.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace sim {
namespace {

const char* track_name(TraceTrack track) {
  switch (track) {
    case TraceTrack::Dma:
      return "DMA";
    case TraceTrack::Mac:
      return "MAC";
    case TraceTrack::Stall:
      return "STALL";
  }
  return "UNKNOWN";
}

std::string json_escape(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (char ch : text) {
    switch (ch) {
      case '\\':
        out += "\\\\";
        break;
      case '"':
        out += "\\\"";
        break;
      case '\n':
        out += "\\n";
        break;
      default:
        out += ch;
        break;
    }
  }
  return out;
}

}  // namespace

TraceWriter::TraceWriter() {
  const TraceTrack tracks[] = {TraceTrack::Dma, TraceTrack::Mac,
                               TraceTrack::Stall};
  for (TraceTrack track : tracks) {
    TraceEvent meta;
    meta.name = "process_name";
    meta.ph = "M";
    meta.pid = static_cast<int>(track);
    meta.tid = 0;
    meta.cat = track_name(track);
    events_.push_back(meta);

    TraceEvent thread_meta;
    thread_meta.name = "thread_name";
    thread_meta.ph = "M";
    thread_meta.pid = static_cast<int>(track);
    thread_meta.tid = 0;
    thread_meta.cat = track_name(track);
    events_.push_back(thread_meta);
  }
}

void TraceWriter::add_complete(TraceTrack track, const std::string& name,
                               int64_t ts, int64_t dur) {
  TraceEvent event;
  event.name = name;
  event.cat = track_name(track);
  event.ph = "X";
  event.pid = static_cast<int>(track);
  event.tid = 0;
  event.ts = ts;
  event.dur = dur;
  events_.push_back(event);
}

void TraceWriter::begin_span(TraceTrack track, const std::string& name,
                             int64_t ts) {
  TraceEvent event;
  event.name = name;
  event.cat = track_name(track);
  event.ph = "B";
  event.pid = static_cast<int>(track);
  event.tid = 0;
  event.ts = ts;
  events_.push_back(event);
}

void TraceWriter::end_span(TraceTrack track, const std::string& name,
                           int64_t ts) {
  TraceEvent event;
  event.name = name;
  event.cat = track_name(track);
  event.ph = "E";
  event.pid = static_cast<int>(track);
  event.tid = 0;
  event.ts = ts;
  events_.push_back(event);
}

std::string TraceWriter::to_json() const {
  std::ostringstream out;
  out << "{\"displayTimeUnit\":\"ns\",\"traceEvents\":[";
  for (size_t i = 0; i < events_.size(); ++i) {
    const TraceEvent& event = events_[i];
    if (i > 0) {
      out << ",";
    }
    out << "{\"name\":\"" << json_escape(event.name) << "\"";
    if (!event.cat.empty()) {
      out << ",\"cat\":\"" << json_escape(event.cat) << "\"";
    }
    out << ",\"ph\":\"" << json_escape(event.ph) << "\""
        << ",\"pid\":" << event.pid << ",\"tid\":" << event.tid
        << ",\"ts\":" << event.ts;
    if (event.ph == "X") {
      out << ",\"dur\":" << event.dur;
    }
    if (event.ph == "M") {
      out << ",\"args\":{\"name\":\"" << json_escape(event.cat) << "\"}";
    }
    out << "}";
  }
  out << "]}";
  return out.str();
}

void TraceWriter::write_file(const std::string& path) const {
  std::ofstream file(path);
  if (!file) {
    throw std::runtime_error("failed to write trace: " + path);
  }
  file << to_json();
}

}  // namespace sim
