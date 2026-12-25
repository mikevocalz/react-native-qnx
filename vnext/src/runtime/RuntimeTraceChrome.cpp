// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/RuntimeTrace.h"

#if RNQNX_ENABLE_FRAME_TRACE
#include <algorithm>
#include <iomanip>
#include <locale>
#include <map>
#include <ostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

// Chrome Trace Event Format:
// https://docs.google.com/document/d/1CvAClvFfyA5R-PhYUmn5OOQtYMH4h6I0nSsKchNAySU
// Perfetto imports it (https://perfetto.dev/docs/)
// and so does chrome://tracing. Only fixed stage names and numbers are written,
// so nothing needs JSON string escaping.
namespace rnqnx::runtime {
namespace {
// Recorder threads are ordinals 1..64. React Native's telemetry was measured
// on the commit thread but recorded on the mounting thread, so it gets tracks
// of its own, starting here. A trace viewer needs the complete events on one
// track to nest; a commit on one thread can overlap a diff on another, so a
// span that would not nest moves to the next telemetry track.
constexpr unsigned kTelemetryTrackBase = 1000;

struct Output {
  std::uint64_t ts;
  std::uint64_t dur;  // Complete events only; orders a parent before its child.
  std::size_t order;
  std::string json;
};

// `ts` and `dur` are microseconds. Integer formatting keeps nanosecond
// precision without locale- or floating-point-dependent output.
void micros(std::ostream& out, std::uint64_t ns) {
  out << ns / 1000 << '.' << std::setw(3) << std::setfill('0') << ns % 1000 << std::setfill(' ');
}

/// One trace event at `at`'s time; args come from `args` (the End record of a
/// complete event, which carries the count).
std::string event(const TraceEvent& at, const TraceEvent& args, char phase, unsigned tid,
                  const std::uint64_t* duration) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"name\":\"" << RuntimeTrace::stageName(at.stage) << "\",\"cat\":\"rnqnx\",\"ph\":\"" << phase
      << "\",\"pid\":1,\"tid\":" << tid << ",\"ts\":";
  micros(out, at.recordedAtNs);
  if (duration != nullptr) {
    out << ",\"dur\":";
    micros(out, *duration);
  }
  if (phase == 'i') out << ",\"s\":\"t\"";
  out << ",\"args\":{\"correlation\":" << args.correlation << ",\"surface\":" << args.surface
      << ",\"surfaceGeneration\":" << args.surfaceGeneration << ",\"count\":" << args.count
      << ",\"unwinding\":" << (args.unwinding ? "true" : "false") << ",\"source\":\""
      << (args.source == TraceTimeSource::Telemetry ? "telemetry" : "recorder") << "\"}}";
  return out.str();
}

std::string threadName(unsigned tid) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << "{\"name\":\"thread_name\",\"ph\":\"M\",\"pid\":1,\"tid\":" << tid << ",\"args\":{\"name\":\"";
  if (tid >= kTelemetryTrackBase) {
    out << "Fabric telemetry (React Native)";
    if (tid > kTelemetryTrackBase) out << ' ' << tid - kTelemetryTrackBase + 1;
  } else {
    out << "rnqnx thread " << tid;
  }
  out << "\"}}";
  return out.str();
}

/// Places [begin, end] on the first telemetry track where it nests inside, or
/// follows, what is already there. `lanes` holds each track's stack of ends.
unsigned placeTelemetry(std::vector<std::vector<std::uint64_t>>& lanes, std::uint64_t begin,
                        std::uint64_t end) {
  for (std::size_t lane = 0;; ++lane) {
    if (lane == lanes.size()) lanes.emplace_back();
    auto& ends = lanes[lane];
    while (!ends.empty() && ends.back() <= begin) ends.pop_back();
    if (ends.empty() || end <= ends.back()) {
      ends.push_back(end);
      return kTelemetryTrackBase + static_cast<unsigned>(lane);
    }
  }
}
}  // namespace

void RuntimeTrace::writeChromeTrace(const TraceSnapshot& snapshot, std::ostream& output) {
  const auto& events = snapshot.events;
  const auto none = events.size();
  // A Begin and its End share stage, correlation, source and (for recorder
  // records) thread. Spans on one recorder thread come from scoped objects and
  // nest, so a stack per key pairs them. A matched pair is one complete ("X")
  // event; an unmatched Begin or End, such as a span the freeze cut off, stays
  // a "B" or "E" event so nothing is invented.
  using Key = std::tuple<TraceStage, std::uint64_t, TraceTimeSource, unsigned>;
  std::map<Key, std::vector<std::size_t>> open;
  std::vector<std::size_t> endFor(events.size(), none);
  std::vector<bool> closes(events.size(), false);
  for (std::size_t i = 0; i < events.size(); ++i) {
    const auto& e = events[i];
    const Key key{e.stage, e.correlation, e.source, e.source == TraceTimeSource::Telemetry ? 0U : e.thread};
    if (e.phase == TracePhase::Begin) {
      open[key].push_back(i);
    } else if (e.phase == TracePhase::End) {
      const auto found = open.find(key);
      if (found != open.end() && !found->second.empty() &&
          events[found->second.back()].recordedAtNs <= e.recordedAtNs) {
        endFor[found->second.back()] = i;
        closes[i] = true;
        found->second.pop_back();
      }
    }
  }

  std::vector<Output> out;
  out.reserve(events.size());
  std::set<unsigned> tracks;
  const auto add = [&](std::uint64_t ts, std::uint64_t dur, unsigned tid, std::string json) {
    tracks.insert(tid);
    out.push_back(Output{ts, dur, out.size(), std::move(json)});
  };
  std::vector<std::size_t> telemetry;
  for (std::size_t i = 0; i < events.size(); ++i) {
    const auto& e = events[i];
    if (closes[i]) continue;
    const bool fromTelemetry = e.source == TraceTimeSource::Telemetry;
    if (fromTelemetry && endFor[i] != none) {
      telemetry.push_back(i);
    } else if (fromTelemetry || e.phase == TracePhase::Instant) {
      // An instant affects no nesting; an unpaired telemetry point is shown as one.
      const auto tid = fromTelemetry ? kTelemetryTrackBase : e.thread;
      add(e.recordedAtNs, 0, tid, event(e, e, 'i', tid, nullptr));
    } else if (endFor[i] != none) {
      const auto& end = events[endFor[i]];
      const auto duration = end.recordedAtNs - e.recordedAtNs;
      add(e.recordedAtNs, duration, e.thread, event(e, end, 'X', e.thread, &duration));
    } else {
      add(e.recordedAtNs, 0, e.thread, event(e, e, e.phase == TracePhase::Begin ? 'B' : 'E', e.thread, nullptr));
    }
  }
  // Telemetry spans are placed in begin order, longest first, so a commit
  // claims its track before the layout inside it.
  const auto span = [&](std::size_t i) { return events[endFor[i]].recordedAtNs - events[i].recordedAtNs; };
  std::stable_sort(telemetry.begin(), telemetry.end(), [&](std::size_t a, std::size_t b) {
    if (events[a].recordedAtNs != events[b].recordedAtNs) return events[a].recordedAtNs < events[b].recordedAtNs;
    return span(a) > span(b);
  });
  std::vector<std::vector<std::uint64_t>> lanes;
  for (const auto i : telemetry) {
    const auto& begin = events[i];
    const auto& end = events[endFor[i]];
    const auto duration = span(i);
    const auto tid = placeTelemetry(lanes, begin.recordedAtNs, end.recordedAtNs);
    add(begin.recordedAtNs, duration, tid, event(begin, end, 'X', tid, &duration));
  }
  // Written in time order; at equal times a parent precedes its child.
  std::stable_sort(out.begin(), out.end(), [](const Output& a, const Output& b) {
    if (a.ts != b.ts) return a.ts < b.ts;
    if (a.dur != b.dur) return a.dur > b.dur;
    return a.order < b.order;
  });

  std::ostringstream encoded;
  encoded.imbue(std::locale::classic());
  encoded << "{\"displayTimeUnit\":\"ms\",\"otherData\":{\"producer\":\"react-native-qnx RuntimeTrace\","
          << "\"schemaVersion\":2,\"session\":" << snapshot.session << ",\"dropped\":" << snapshot.dropped
          << ",\"clock\":\"std::chrono::steady_clock, session-relative, microseconds\"},\"traceEvents\":["
          << "{\"name\":\"process_name\",\"ph\":\"M\",\"pid\":1,\"tid\":0,\"args\":{\"name\":\"react-native-qnx\"}}";
  for (const auto tid : tracks) encoded << ',' << threadName(tid);
  for (const auto& item : out) encoded << ',' << item.json;
  encoded << "]}\n";
  output << encoded.str();
  if (!output) throw std::runtime_error("trace export failed");
}
}  // namespace rnqnx::runtime
#endif
