// SPDX-License-Identifier: MIT
#include "RootHostServices.h"

#include "HostError.h"

#include <QMetaObject>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <exception>
#include <utility>
#include <vector>

namespace rnqnx::embedhost {
namespace {

/// The mounted apps, oldest first. GUI thread only.
std::vector<RootHostServices*>& mounted() {
  static std::vector<RootHostServices*> roots;
  return roots;
}

}  // namespace

RootHostServices::RootHostServices(std::function<bool()> isRunningJavaScript)
    : isRunningJavaScript_(std::move(isRunningJavaScript)) {}

std::shared_ptr<RootHostServices> RootHostServices::create(std::function<bool()> isRunningJavaScript) {
  std::shared_ptr<RootHostServices> services(new RootHostServices(std::move(isRunningJavaScript)));
  mounted().push_back(services.get());
  return services;
}

RootHostServices::~RootHostServices() {
  close();
}

std::shared_ptr<RootHostServices> RootHostServices::current() {
  for (RootHostServices* root : mounted()) {
    if (root->isRunningJavaScript_()) return root->shared_from_this();
  }
  throw codedError("embed/no-app", "no mounted app is running JavaScript on this thread");
}

void RootHostServices::deliverToAll(std::uint32_t kind, std::int64_t a, std::int64_t b) {
  // A listener may unmount an app; walk a copy that keeps each one alive.
  std::vector<std::shared_ptr<RootHostServices>> roots;
  for (RootHostServices* root : mounted()) roots.push_back(root->shared_from_this());
  for (const auto& root : roots) root->deliver(kind, a, b);
}

std::uint64_t RootHostServices::addEventSink(EventSink sink) {
  if (closed_) return 0;
  eventSinks_.emplace(nextId_, std::move(sink));
  return nextId_++;
}

std::uint64_t RootHostServices::addInputSink(InputSink sink) {
  if (closed_) return 0;
  inputSinks_.emplace(nextId_, std::move(sink));
  return nextId_++;
}

std::uint64_t RootHostServices::addCloseAction(std::function<void()> action) {
  if (closed_) return 0;
  closeActions_.emplace(nextId_, std::move(action));
  return nextId_++;
}

void RootHostServices::remove(std::uint64_t id) {
  eventSinks_.erase(id);
  inputSinks_.erase(id);
  closeActions_.erase(id);
}

std::uint64_t RootHostServices::nextCaptureToken() {
  static std::atomic<std::uint64_t> next{1};
  return next.fetch_add(1);
}

void RootHostServices::deliver(std::uint32_t kind, std::int64_t a, std::int64_t b) {
  // A sink may remove itself or another, or add one, while it runs: the pass
  // walks a copy and skips a sink that was removed since the copy was made.
  const std::vector<std::pair<std::uint64_t, EventSink>> sinks(eventSinks_.begin(), eventSinks_.end());
  for (const auto& [id, sink] : sinks) {
    if (eventSinks_.count(id) != 0) sink(kind, a, b);
  }
}

bool RootHostServices::deliverInput(std::uint32_t kind, std::int32_t value) {
  const std::vector<std::pair<std::uint64_t, InputSink>> sinks(inputSinks_.begin(), inputSinks_.end());
  bool handled = false;
  for (const auto& [id, sink] : sinks) {
    if (inputSinks_.count(id) == 0) continue;
    try {
      handled = sink(kind, value) || handled;
    } catch (const std::exception& error) {
      // The listener ran and threw. The app did take the control, so the host
      // must not also run its default, and the other listeners still hear it.
      qWarning("rnqnx embed: an input listener threw: %s", error.what());
      handled = true;
    }
  }
  return handled;
}

void RootHostServices::runOnWorker(std::function<void()> job) {
  worker_.post(std::move(job));
}

void RootHostServices::runOnGui(std::function<void()> work) {
  // Only the worker calls this off the GUI thread, and close() joins the
  // worker before it deletes the receiver.
  if (!guiReceiver_) return;
  QMetaObject::invokeMethod(guiReceiver_.get(), std::move(work), Qt::QueuedConnection);
}

void RootHostServices::close() {
  if (closed_) return;
  closed_ = true;
  auto& roots = mounted();
  roots.erase(std::remove(roots.begin(), roots.end(), this), roots.end());
  worker_.stop();
  guiReceiver_.reset();
  const auto actions = std::move(closeActions_);
  closeActions_.clear();
  for (const auto& [id, action] : actions) action();
  eventSinks_.clear();
  inputSinks_.clear();
}

}  // namespace rnqnx::embedhost
