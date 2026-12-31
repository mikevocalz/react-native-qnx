// SPDX-License-Identifier: MIT
#include "react-native-qnx/fabric/QtScrollStateSync.h"

#include <react/renderer/graphics/Float.h>

#include <QQuickItem>
#include <QVariant>

#include <memory>
#include <utility>

namespace rnqnx::fabric {

void QtScrollStateSync::setState(
    const std::shared_ptr<const facebook::react::State>& state) {
  state_ = std::dynamic_pointer_cast<const ScrollState>(state);
}

void QtScrollStateSync::sync(const QQuickItem& flickable) {
  if (state_ == nullptr) return;
  const facebook::react::Point offset{
      .x = static_cast<facebook::react::Float>(
          flickable.property("contentX").toDouble()),
      .y = static_cast<facebook::react::Float>(
          flickable.property("contentY").toDouble())};
  if (lastQueued_ == offset) return;
  lastQueued_ = offset;
  // The callback runs later, on the thread that flushes the event queue, with
  // the data of the newest committed state. Copying that data keeps
  // contentBoundingRect, which layout owns. Returning nullptr cancels the
  // update, so an offset the state already holds costs no commit.
  state_->updateState(
      [offset](const facebook::react::ScrollViewState& current)
          -> facebook::react::StateData::Shared {
        if (current.contentOffset == offset) return nullptr;
        auto next = current;
        next.contentOffset = offset;
        return std::make_shared<const facebook::react::ScrollViewState>(
            std::move(next));
      });
}

}  // namespace rnqnx::fabric
