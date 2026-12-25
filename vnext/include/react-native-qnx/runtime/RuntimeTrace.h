#pragma once

#ifndef RNQNX_ENABLE_FRAME_TRACE
#define RNQNX_ENABLE_FRAME_TRACE 0
#endif

#if RNQNX_ENABLE_FRAME_TRACE
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iosfwd>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace rnqnx::runtime {

enum class TraceStage {
  Evaluate,
  SurfaceStart,
  SurfaceStop,
  QueueAdmission,
  QueueExecute,
  QueueClose,
  /// React Native's own TransactionTelemetry for one mounted transaction:
  /// commit (shadow-tree commit), layout (Yoga, inside commit) and diff.
  FabricCommit,
  FabricLayout,
  FabricDiff,
  /// Applying one transaction's mutations to Qt items; count = mutations.
  Mount,
  /// QQuickWindow::frameSwapped: Qt queued a frame for presenting
  /// (https://doc.qt.io/qt-6/qquickwindow.html#frameSwapped). Not compositor
  /// presentation, display scan-out or a photon.
  FrameSwap,
};
enum class TracePhase { Begin, End, Instant };
/// Where a timestamp came from: this recorder's clock read, or a time point
/// React Native measured (TransactionTelemetry, the same steady clock).
enum class TraceTimeSource : std::uint8_t { Recorder, Telemetry };

struct TraceEvent {
  std::uint64_t sequence;
  std::uint64_t recordedAtNs;
  std::uint64_t correlation;
  std::int64_t surface;
  std::uint64_t surfaceGeneration;
  unsigned thread;
  TraceStage stage;
  TracePhase phase;
  bool unwinding;
  /// Mutations for Mount, affected layout nodes for FabricLayout, else 0.
  std::uint32_t count;
  TraceTimeSource source;
};

struct TraceSnapshot {
  std::uint64_t session;
  std::uint64_t dropped;
  std::vector<TraceEvent> events;
};

/// Internal diagnostic session. No source URLs, user strings or arbitrary data.
/// Storage is allocated once; recording holds a lock only while copying a record.
/// Freeze after stopping the workload, then serialize outside callbacks/locks.
class RuntimeTrace final {
 public:
  using Clock = std::chrono::steady_clock;
  explicit RuntimeTrace(std::size_t capacity);
  std::uint64_t nextId() noexcept;
  void record(TraceStage stage, TracePhase phase, std::uint64_t correlation,
              std::int64_t surface = 0, std::uint64_t generation = 0,
              bool unwinding = false, std::uint32_t count = 0) noexcept;
  /// A span measured elsewhere on this clock, recorded as a Begin/End pair with
  /// source Telemetry. Both records are kept or neither is (a full session
  /// counts two drops). Skipped, uncounted, when either point is unset
  /// (Clock::time_point::max()), precedes the session or ends before it begins.
  void recordSpan(TraceStage stage, std::uint64_t correlation, Clock::time_point begin,
                  Clock::time_point end, std::int64_t surface = 0, std::uint32_t count = 0) noexcept;
  TraceSnapshot freeze();
  /// Schema 2: schema 1 plus `count`, `source` and the Fabric/mount/swap stages.
  static void writeJson(const TraceSnapshot& snapshot, std::ostream& output);
  /// Chrome Trace Event Format JSON (https://docs.google.com/document/d/1CvAClvFfyA5R-PhYUmn5OOQtYMH4h6I0nSsKchNAySU),
  /// which Perfetto (https://ui.perfetto.dev) and chrome://tracing open.
  /// Paired spans become complete ("X") events; see RuntimeTraceChrome.cpp.
  static void writeChromeTrace(const TraceSnapshot& snapshot, std::ostream& output);
  static const char* stageName(TraceStage stage) noexcept;

 private:
  struct Pending {
    TraceStage stage;
    TracePhase phase;
    std::uint64_t correlation;
    std::int64_t surface;
    std::uint64_t generation;
    bool unwinding;
    std::uint32_t count;
    TraceTimeSource source;
    std::uint64_t atNs;  // Ignored for TraceTimeSource::Recorder.
  };
  /// Stores all `records` or none of them, under one lock acquisition.
  void store(const Pending* records, std::size_t size) noexcept;

  const Clock::time_point origin_{Clock::now()};
  const std::uint64_t session_;
  std::mutex mutex_;
  std::vector<TraceEvent> storage_;
  std::array<std::thread::id, 64> threads_{};
  unsigned threadCount_{0};
  std::size_t count_{0};
  std::uint64_t dropped_{0};
  std::atomic<std::uint64_t> nextId_{1};
  std::atomic<std::uint64_t> recorderFailures_{0};
  bool frozen_{false};
};

/// An end marker means this native boundary returned/unwound, not success,
/// a mounted frame, compositor presentation or a physical display observation.
class TraceSpan final {
 public:
  /// `correlation` 0 takes a fresh RuntimeTrace::nextId(); pass one to group
  /// this span with records made elsewhere (a transaction's telemetry).
  TraceSpan(std::shared_ptr<RuntimeTrace> trace, TraceStage stage,
            std::int64_t surface = 0, std::uint64_t generation = 0,
            std::uint64_t correlation = 0);
  ~TraceSpan();
  TraceSpan(const TraceSpan&) = delete;
  TraceSpan& operator=(const TraceSpan&) = delete;
  /// Carried on the End record, for work whose size is known only after it.
  void setCount(std::uint32_t count) noexcept { count_ = count; }

 private:
  std::shared_ptr<RuntimeTrace> trace_;
  TraceStage stage_;
  std::int64_t surface_;
  std::uint64_t generation_;
  std::uint64_t correlation_{0};
  std::uint32_t count_{0};
  int exceptions_;
};
} // namespace rnqnx::runtime
#endif
