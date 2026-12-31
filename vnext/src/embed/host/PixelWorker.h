// SPDX-License-Identifier: MIT
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace rnqnx::embedhost {

/// One thread that runs pixel jobs (scaling, edits) in the order they were
/// posted, so the GUI thread never does them. The thread starts with the
/// first job. Jobs work on images they were handed and call nothing else in
/// the library but the completion they were given.
class PixelWorker final {
 public:
  PixelWorker() = default;
  ~PixelWorker();
  PixelWorker(const PixelWorker&) = delete;
  PixelWorker& operator=(const PixelWorker&) = delete;

  /// Queues `job`. Dropped when the worker has stopped.
  void post(std::function<void()> job);
  /// Waits for the job that is running, drops the ones still queued and ends
  /// the thread. Idempotent.
  void stop();

 private:
  void run();

  std::mutex mutex_;
  std::condition_variable wake_;
  std::deque<std::function<void()>> jobs_;
  bool stopped_{false};
  std::thread thread_;
};

}  // namespace rnqnx::embedhost
