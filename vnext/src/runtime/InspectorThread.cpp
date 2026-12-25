// SPDX-License-Identifier: MIT
#include "InspectorThread.h"

#include <QObject>
#include <QThread>

#include <condition_variable>
#include <cstdio>
#include <exception>
#include <stdexcept>
#include <utility>

namespace rnqnx::runtime::inspector {

InspectorQueue::InspectorQueue(QueuedCallTarget& receiver, std::thread::id owner)
    : receiver_(&receiver), owner_(owner) {}

bool InspectorQueue::post(std::function<void()> work) {
  std::lock_guard lock(mutex_);
  if (receiver_ == nullptr) return false;
  // QueuedCallTarget::event reports an exception that leaves `work` and keeps
  // the loop running, so nothing more is needed here.
  receiver_->postCall(std::move(work));
  return true;
}

bool InspectorQueue::runOrPost(std::function<void()> work) {
  if (isCurrent()) {
    {
      std::lock_guard lock(mutex_);
      if (receiver_ == nullptr) return false;
    }
    // On the inspector thread nothing this uses can go away before it
    // returns: the destructor closes the queue from another thread and then
    // joins this one.
    work();
    return true;
  }
  return post(std::move(work));
}

bool InspectorQueue::isCurrent() const noexcept {
  return std::this_thread::get_id() == owner_;
}

void InspectorQueue::close() {
  std::lock_guard lock(mutex_);
  receiver_ = nullptr;
}

InspectorThread::InspectorThread()
    : thread_(std::make_unique<QThread>()), receiver_(new QueuedCallTarget()) {
  thread_->setObjectName(QStringLiteral("rnqnx-inspector"));
  receiver_->moveToThread(thread_.get());
  // Qt: "When this signal is emitted, the event loop has already stopped
  // running. No more events will be processed in the thread, except for
  // deferred deletion events." (QThread::finished). The receiver and the
  // sockets and timers parented to it are therefore deleted on this thread.
  QObject::connect(thread_.get(), &QThread::finished, receiver_, &QObject::deleteLater);

  std::mutex mutex;
  std::condition_variable ready;
  bool running = false;
  std::thread::id startedOn;
  // Runs first on the new thread, inside exec(), so `running` means the event
  // loop accepts queued calls.
  receiver_->postCall([&] {
    std::lock_guard lock(mutex);
    startedOn = std::this_thread::get_id();
    running = true;
    ready.notify_one();
  });
  thread_->start();
  {
    std::unique_lock lock(mutex);
    ready.wait(lock, [&] { return running; });
  }
  queue_ = std::make_shared<InspectorQueue>(*receiver_, startedOn);
}

InspectorThread::~InspectorThread() {
  if (isCurrent()) {
    std::fprintf(stderr, "RNQNX_FATAL InspectorThread destroyed on its own thread\n");
    std::terminate();
  }
  queue_->close();
  thread_->quit();
  thread_->wait();
  // receiver_ was deleted on the inspector thread (finished -> deleteLater).
  receiver_ = nullptr;
}

void InspectorThread::call(const std::function<void()>& work) {
  if (isCurrent()) {
    work();
    return;
  }
  // The caller's stack outlives `finished`, so capturing by reference is sound.
  std::exception_ptr failure;
  std::mutex mutex;
  std::condition_variable finishedSignal;
  bool finished = false;
  const bool queued = queue_->post([&] {
    try {
      work();
    } catch (...) {
      failure = std::current_exception();
    }
    std::lock_guard lock(mutex);
    finished = true;
    finishedSignal.notify_one();
  });
  if (!queued) {
    throw std::runtime_error("The inspector thread is not running");
  }
  {
    std::unique_lock lock(mutex);
    finishedSignal.wait(lock, [&] { return finished; });
  }
  if (failure) {
    std::rethrow_exception(failure);
  }
}

}  // namespace rnqnx::runtime::inspector
