#include "react-native-qnx/runtime/RuntimeTrace.h"
#include "react-native-qnx/runtime/RuntimeTraceOutput.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <iostream>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <thread>

#include <sys/stat.h>
#include <unistd.h>

using namespace rnqnx::runtime;

namespace {
void require(bool valid, const char* failure) {
  if (!valid) throw std::runtime_error(failure);
}
void boundedAndFrozen() {
  RuntimeTrace trace(2);
  trace.record(TraceStage::QueueAdmission, TracePhase::Instant, 41);
  trace.record(TraceStage::QueueAdmission, TracePhase::Instant, 42);
  trace.record(TraceStage::QueueAdmission, TracePhase::Instant, 43);
  const auto first = trace.freeze();
  require(first.events.size() == 2 && first.dropped == 1, "capacity/drop accounting");
  require(first.events[0].correlation == 41 && first.events[1].correlation == 42, "first records retained");
  trace.record(TraceStage::Evaluate, TracePhase::Begin, 99);
  const auto second = trace.freeze();
  require(second.events.size() == 2 && second.dropped == 1, "freeze prevents future records");
  for (const auto capacity : {0U, 65537U}) {
    bool rejected = false;
    try { RuntimeTrace invalid(capacity); } catch (const std::invalid_argument&) { rejected = true; }
    require(rejected, "invalid capacity rejected");
  }
}
void runWorkers(RuntimeTrace& trace, unsigned count, unsigned records) {
  std::mutex mutex;
  std::condition_variable changed;
  unsigned ready = 0;
  bool released = false;
  std::vector<std::thread> workers;
  workers.reserve(count);
  const auto releaseAndJoin = [&] {
    { std::lock_guard lock(mutex); released = true; }
    changed.notify_all();
    for (auto& worker : workers) if (worker.joinable()) worker.join();
  };
  try {
    for (unsigned i = 0; i < count; ++i) workers.emplace_back([&] {
      {
        std::unique_lock lock(mutex);
        ++ready;
        changed.notify_all();
        changed.wait(lock, [&] { return released; });
      }
      for (unsigned i = 0; i < records; ++i) {
        trace.record(TraceStage::QueueAdmission, TracePhase::Instant, trace.nextId());
      }
    });
    bool started;
    {
      std::unique_lock lock(mutex);
      started = changed.wait_for(lock, std::chrono::seconds(3), [&] { return ready == count; });
    }
    releaseAndJoin();
    require(started, "worker startup predicate");
  } catch (...) {
    releaseAndJoin();
    throw;
  }
}
void concurrentOrder() {
  RuntimeTrace trace(1000);
  runWorkers(trace, 4, 100);
  auto snapshot = trace.freeze();
  require(snapshot.events.size() == 400 && snapshot.dropped == 0, "concurrent accounting");
  std::set<unsigned> threads;
  std::set<std::uint64_t> correlations;
  std::uint64_t timestamp = 0;
  for (std::size_t i = 0; i < snapshot.events.size(); ++i) {
    const auto& event = snapshot.events[i];
    require(event.sequence == i + 1 && event.recordedAtNs >= timestamp, "monotonic record order");
    timestamp = event.recordedAtNs;
    threads.insert(event.thread);
    correlations.insert(event.correlation);
  }
  require(threads.size() == 4 && correlations.size() == 400, "thread/correlation identities");
  RuntimeTrace overflow(17);
  runWorkers(overflow, 4, 100);
  const auto full = overflow.freeze();
  require(full.events.size() == 17 && full.dropped == 383, "concurrent overflow accounting");
  RuntimeTrace threadLimit(100);
  runWorkers(threadLimit, 65, 1);
  const auto limited = threadLimit.freeze();
  require(limited.events.size() == 64 && limited.dropped == 1, "bounded thread registration");
}
class GroupedNumbers final : public std::numpunct<char> {
 protected:
  char do_thousands_sep() const override { return ','; }
  std::string do_grouping() const override { return "\3"; }
};
void spansAndExport() {
  auto trace = std::make_shared<RuntimeTrace>(20);
  {
    TraceSpan span(trace, TraceStage::SurfaceStart, 11, 101);
  }
  try {
    TraceSpan span(trace, TraceStage::Evaluate);
    throw std::runtime_error("private test payload must not be exported");
  } catch (const std::runtime_error&) {}
  const auto snapshot = trace->freeze();
  require(snapshot.events.size() == 4, "paired spans");
  require(snapshot.events[0].correlation == snapshot.events[1].correlation &&
          snapshot.events[0].surfaceGeneration == 101, "span/generation identity");
  require(!snapshot.events[1].unwinding && snapshot.events[3].unwinding, "unwind boundary flag");
  std::ostringstream output;
  RuntimeTrace::writeJson(snapshot, output);
  require(output.str().find("private test payload") == std::string::npos, "no exception content");
  require(output.str().find("\"schemaVersion\":2") != std::string::npos &&
          output.str().find("session-relative") != std::string::npos, "versioned clock contract");
  std::ostringstream broken;
  broken.setstate(std::ios::badbit);
  bool rejected = false;
  try { RuntimeTrace::writeJson(snapshot, broken); } catch (const std::runtime_error&) { rejected = true; }
  require(rejected, "export error surfaced");
  auto localized = snapshot;
  localized.session = 1234567;
  std::ostringstream grouped;
  grouped.imbue(std::locale(std::locale::classic(), new GroupedNumbers));
  RuntimeTrace::writeJson(localized, grouped);
  require(grouped.str().find("\"session\":1234567") != std::string::npos &&
          grouped.str().find("1,234,567") == std::string::npos, "locale-independent JSON numbers");
  RuntimeTrace another(1);
  require(another.freeze().session != snapshot.session, "session identity");
}
void telemetrySpans() {
  using Clock = RuntimeTrace::Clock;
  auto trace = std::make_shared<RuntimeTrace>(64);
  // Real time points between session start and now, in the order React Native
  // takes them for one transaction: commit wraps layout, then the diff.
  std::array<Clock::time_point, 6> at{};
  for (auto& point : at) point = Clock::now();
  const auto id = trace->nextId();
  trace->recordSpan(TraceStage::FabricCommit, id, at[0], at[3], 11);
  trace->recordSpan(TraceStage::FabricLayout, id, at[1], at[2], 11, 3);
  trace->recordSpan(TraceStage::FabricDiff, id, at[4], at[5], 11);
  trace->recordSpan(TraceStage::FabricCommit, id, Clock::time_point::max(), at[3]);  // unset begin
  trace->recordSpan(TraceStage::FabricCommit, id, at[0], Clock::time_point::max());  // unset end
  trace->recordSpan(TraceStage::FabricCommit, id, at[3], at[0]);                      // reversed
  trace->recordSpan(TraceStage::FabricCommit, id, Clock::time_point{}, at[3]);       // before session
  {
    TraceSpan mount(trace, TraceStage::Mount, 11, 0, id);
    mount.setCount(42);
  }
  trace->record(TraceStage::FrameSwap, TracePhase::Instant, trace->nextId());
  const auto snapshot = trace->freeze();
  const auto& e = snapshot.events;
  require(e.size() == 9 && snapshot.dropped == 0, "unset, reversed and pre-session spans are skipped");
  for (std::size_t i = 0; i < 6; ++i) {
    require(e[i].source == TraceTimeSource::Telemetry && e[i].correlation == id && e[i].surface == 11 &&
            e[i].phase == (i % 2 == 0 ? TracePhase::Begin : TracePhase::End), "telemetry pair identity");
  }
  for (std::size_t i = 6; i < e.size(); ++i) require(e[i].source == TraceTimeSource::Recorder, "recorder source");
  require(e[0].recordedAtNs <= e[2].recordedAtNs && e[3].recordedAtNs <= e[1].recordedAtNs,
          "layout nested in commit");
  require(e[1].recordedAtNs <= e[4].recordedAtNs && e[5].recordedAtNs <= e[6].recordedAtNs,
          "commit, diff, then mount");
  require(e[3].count == 3 && e[2].count == 0 && e[7].count == 42 && e[6].correlation == id,
          "counts ride on End; mount shares the transaction correlation");
  std::ostringstream native;
  RuntimeTrace::writeJson(snapshot, native);
  require(native.str().find("\"stage\":\"fabric.layout\"") != std::string::npos &&
          native.str().find("\"source\":\"telemetry\"") != std::string::npos &&
          native.str().find("\"count\":42") != std::string::npos, "native schema 2 fields");

  // A pair is stored whole or not at all, so no half span reaches an export.
  RuntimeTrace full(3);
  full.record(TraceStage::Evaluate, TracePhase::Begin, 1);
  full.record(TraceStage::Evaluate, TracePhase::End, 1);
  const auto inside = Clock::now();  // after `full` began, unlike `at`
  full.recordSpan(TraceStage::FabricCommit, 2, inside, Clock::now());
  full.record(TraceStage::FrameSwap, TracePhase::Instant, 3);
  const auto bounded = full.freeze();
  require(bounded.events.size() == 3 && bounded.dropped == 2 &&
          bounded.events[2].stage == TraceStage::FrameSwap, "telemetry pair dropped whole");
}

TraceEvent at(std::uint64_t ns, TraceStage stage, TracePhase phase, std::uint64_t correlation, unsigned thread,
              TraceTimeSource source = TraceTimeSource::Recorder, std::uint32_t count = 0) {
  return TraceEvent{0, ns, correlation, 11, 0, thread, stage, phase, false, count, source};
}

std::size_t occurrences(const std::string& text, const std::string& needle) {
  std::size_t found = 0;
  for (auto at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) ++found;
  return found;
}

void chromeExport() {
  constexpr auto T = TraceTimeSource::Telemetry;
  using P = TracePhase;
  using S = TraceStage;
  TraceSnapshot snapshot{7, 0, {
      // Transaction 5: commit 1.000-9.000 us wraps layout 3.000-6.000 us.
      at(1000, S::FabricCommit, P::Begin, 5, 2, T), at(9000, S::FabricCommit, P::End, 5, 2, T),
      at(3000, S::FabricLayout, P::Begin, 5, 2, T), at(6000, S::FabricLayout, P::End, 5, 2, T, 3),
      // Its diff, 8.500-12.250 us, overlaps the commit without nesting in it.
      at(8500, S::FabricDiff, P::Begin, 5, 2, T), at(12250, S::FabricDiff, P::End, 5, 2, T),
      // Mount on the recorder's thread 2, nesting an evaluate on the same thread.
      at(13000, S::Mount, P::Begin, 5, 2), at(13100, S::Evaluate, P::Begin, 8, 2),
      at(13200, S::Evaluate, P::End, 8, 2), at(20001, S::Mount, P::End, 5, 2, TraceTimeSource::Recorder, 42),
      at(21000, S::FrameSwap, P::Instant, 9, 3),
      // Cut off by freeze: a Begin with no End.
      at(22000, S::SurfaceStop, P::Begin, 10, 2),
  }};
  std::ostringstream chrome;
  chrome.imbue(std::locale(std::locale::classic(), new GroupedNumbers));
  RuntimeTrace::writeChromeTrace(snapshot, chrome);
  const auto json = chrome.str();
  const auto has = [&](const std::string& text) { return json.find(text) != std::string::npos; };
  require(has("\"name\":\"fabric.commit\",\"cat\":\"rnqnx\",\"ph\":\"X\",\"pid\":1,\"tid\":1000,\"ts\":1.000,"
              "\"dur\":8.000"), "commit is a complete event on the first telemetry track");
  require(has("\"name\":\"fabric.layout\",\"cat\":\"rnqnx\",\"ph\":\"X\",\"pid\":1,\"tid\":1000,\"ts\":3.000,"
              "\"dur\":3.000") && has("\"count\":3"), "layout nests in its commit's track");
  require(has("\"name\":\"fabric.diff\",\"cat\":\"rnqnx\",\"ph\":\"X\",\"pid\":1,\"tid\":1001,\"ts\":8.500,"
              "\"dur\":3.750"), "an overlapping diff moves to a second telemetry track");
  require(has("\"name\":\"fabric.mount\",\"cat\":\"rnqnx\",\"ph\":\"X\",\"pid\":1,\"tid\":2,\"ts\":13.000,"
              "\"dur\":7.001") && has("\"count\":42"), "mount carries its End count");
  require(has("\"name\":\"host.evaluate\",\"cat\":\"rnqnx\",\"ph\":\"X\",\"pid\":1,\"tid\":2,\"ts\":13.100,"
              "\"dur\":0.100"), "nested recorder span");
  require(has("\"name\":\"frame.swap\",\"cat\":\"rnqnx\",\"ph\":\"i\",\"pid\":1,\"tid\":3,\"ts\":21.000,\"s\":\"t\""),
          "frame swap is a thread-scoped instant");
  require(has("\"name\":\"surface.stop\",\"cat\":\"rnqnx\",\"ph\":\"B\""), "unmatched Begin is kept, not closed");
  require(occurrences(json, "\"ph\":\"X\"") == 5 && occurrences(json, "\"ph\":\"E\"") == 0, "every pair once");
  require(has("\"name\":\"Fabric telemetry (React Native)\"") && has("\"name\":\"Fabric telemetry (React Native) 2\"") &&
          has("\"name\":\"rnqnx thread 2\"") && has("\"name\":\"rnqnx thread 3\""), "track names");
  require(has("\"schemaVersion\":2,\"session\":7,\"dropped\":0"), "session provenance");
  require(json.find("13,000") == std::string::npos, "locale-independent numbers");
  // Time order, and the commit (longer) before anything else starting at 1 us.
  require(json.find("fabric.commit") < json.find("fabric.layout") &&
          json.find("fabric.layout") < json.find("fabric.diff") &&
          json.find("fabric.diff") < json.find("fabric.mount"), "events in time order");
  std::ostringstream broken;
  broken.setstate(std::ios::badbit);
  bool rejected = false;
  try { RuntimeTrace::writeChromeTrace(snapshot, broken); } catch (const std::runtime_error&) { rejected = true; }
  require(rejected, "chrome export error surfaced");
}

// The JS thread commits and the GUI thread mounts and swaps: one session
// takes both at once, and every telemetry pair stays adjacent.
void concurrentProducers() {
  auto trace = std::make_shared<RuntimeTrace>(4096);
  std::thread js([trace] {
    for (int i = 0; i < 500; ++i) {
      const auto begin = RuntimeTrace::Clock::now();
      trace->recordSpan(TraceStage::FabricCommit, trace->nextId(), begin, RuntimeTrace::Clock::now());
    }
  });
  std::thread gui([trace] {
    for (int i = 0; i < 500; ++i) {
      TraceSpan mount(trace, TraceStage::Mount);
      trace->record(TraceStage::FrameSwap, TracePhase::Instant, trace->nextId());
    }
  });
  js.join();
  gui.join();
  const auto snapshot = trace->freeze();
  require(snapshot.events.size() == 2500 && snapshot.dropped == 0, "concurrent producer accounting");
  for (std::size_t i = 0; i < snapshot.events.size(); ++i) {
    const auto& event = snapshot.events[i];
    if (event.source == TraceTimeSource::Telemetry && event.phase == TracePhase::Begin) {
      require(i + 1 < snapshot.events.size() && snapshot.events[i + 1].phase == TracePhase::End &&
              snapshot.events[i + 1].correlation == event.correlation, "telemetry pair adjacent");
    }
  }
  std::ostringstream chrome;
  RuntimeTrace::writeChromeTrace(snapshot, chrome);
  require(occurrences(chrome.str(), "\"ph\":\"X\"") == 1000 && occurrences(chrome.str(), "\"ph\":\"B\"") == 0,
          "every concurrent span pairs");
}

void fileExport() {
  const auto dir = std::filesystem::temp_directory_path() /
                   ("rnqnx-trace-" + std::to_string(static_cast<long long>(::getpid())));
  std::filesystem::remove_all(dir);
  std::filesystem::create_directory(dir);
  struct Cleanup {
    std::filesystem::path path;
    ~Cleanup() { std::filesystem::remove_all(path); }
  } cleanup{dir};
  RuntimeTrace trace(4);
  trace.record(TraceStage::FrameSwap, TracePhase::Instant, 5);
  const auto snapshot = trace.freeze();
  const auto path = (dir / "trace.json").string();
  exportTraceFile(snapshot, TraceFileFormat::Chrome, path);
  struct stat info{};
  require(::stat(path.c_str(), &info) == 0 && (info.st_mode & 0777) == 0600, "owner-only export");
  std::ifstream written(path);
  const std::string text((std::istreambuf_iterator<char>(written)), std::istreambuf_iterator<char>());
  require(text.find("\"traceEvents\"") != std::string::npos, "exported chrome trace");
  const auto refuses = [&](const std::string& target) {
    try {
      exportTraceFile(snapshot, TraceFileFormat::Native, target);
    } catch (const std::runtime_error&) {
      return true;
    }
    return false;
  };
  require(refuses(path), "export never replaces an existing file");
  const auto link = (dir / "link.json").string();
  const auto victim = dir / "victim.json";
  std::filesystem::create_symlink(victim, link);
  require(refuses(link) && !std::filesystem::exists(victim), "export never follows a symbolic link");
  require(refuses((dir / "missing" / "trace.json").string()), "missing directory reported");
  const auto native = (dir / "native.json").string();
  exportTraceFile(snapshot, TraceFileFormat::Native, native);
  std::ifstream nativeFile(native);
  const std::string nativeText((std::istreambuf_iterator<char>(nativeFile)), std::istreambuf_iterator<char>());
  require(nativeText.find("\"schemaVersion\":2") != std::string::npos, "native format selected");
}

/// The trace the CMake script parses as JSON: telemetry, mount and swap.
void chromeSample(std::ostream& output) {
  auto trace = std::make_shared<RuntimeTrace>(16);
  std::array<RuntimeTrace::Clock::time_point, 4> at{};
  for (auto& point : at) point = RuntimeTrace::Clock::now();
  trace->recordSpan(TraceStage::FabricCommit, 17, at[0], at[3], 11);
  trace->recordSpan(TraceStage::FabricLayout, 17, at[1], at[2], 11, 2);
  {
    TraceSpan mount(trace, TraceStage::Mount, 11, 0, 17);
    mount.setCount(5);
  }
  trace->record(TraceStage::FrameSwap, TracePhase::Instant, 18);
  trace->record(TraceStage::SurfaceStop, TracePhase::Begin, 19);
  RuntimeTrace::writeChromeTrace(trace->freeze(), output);
}
} // namespace
int main(int argc, char** argv) {
  try {
    if (argc == 2 && std::string_view(argv[1]) == "--json") {
      RuntimeTrace trace(2);
      trace.record(TraceStage::QueueAdmission, TracePhase::Instant, 17);
      RuntimeTrace::writeJson(trace.freeze(), std::cout);
      return 0;
    }
    if (argc == 2 && std::string_view(argv[1]) == "--chrome") {
      chromeSample(std::cout);
      return 0;
    }
    boundedAndFrozen();
    concurrentOrder();
    spansAndExport();
    telemetrySpans();
    chromeExport();
    concurrentProducers();
    fileExport();
    std::cout << "RNQNX_RUNTIME_TRACE_OK capacity drop order thread span freeze export telemetry chrome file\n";
  } catch (const std::exception& error) {
    std::cerr << "RNQNX_RUNTIME_TRACE_FAIL " << error.what() << '\n';
    return 1;
  }
  return 0;
}
