// SPDX-License-Identifier: MIT
#pragma once

#include <react/renderer/components/scrollview/ScrollViewState.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/core/State.h>
#include <react/renderer/graphics/Point.h>

#include <memory>
#include <optional>

class QQuickItem;

namespace rnqnx::fabric {

/// Keeps a ScrollView's Fabric state in step with its Flickable.
///
/// `ScrollViewShadowNode::getContentOriginOffset()` reads
/// `ScrollViewState::contentOffset`, and `measure()`, `measureInWindow()` and
/// `getRelativeLayoutMetrics` subtract it from everything inside the scroll
/// view. iOS writes it in `RCTScrollViewComponentView
/// _updateStateWithContentOffset` and Android in
/// `ReactScrollViewHelper.updateFabricScrollState`. Without it a scrolled
/// list measures its rows where they were before the scroll, and Pressable
/// drops a tap as soon as the touch moves.
///
/// The state object changes with every commit that touches the node, so the
/// adapter hands over the newest one on each Create and Update mutation. The
/// offset travels one way only: the committed state is never applied back to
/// the Flickable.
///
/// Used from the UI thread. The update itself is queued on React Native's
/// event dispatcher, which is safe to call from any thread.
class QtScrollStateSync final {
 public:
  /// Takes the state of the newest shadow view for this ScrollView. A state
  /// of another type (or none) turns `sync` into a no-op.
  void setState(const std::shared_ptr<const facebook::react::State>& state);

  /// Queues a state update carrying the Flickable's current `contentX` and
  /// `contentY`, unless that offset was the last one queued.
  void sync(const QQuickItem& flickable);

 private:
  using ScrollState =
      facebook::react::ConcreteState<facebook::react::ScrollViewState>;

  std::shared_ptr<const ScrollState> state_;
  std::optional<facebook::react::Point> lastQueued_;
};

}  // namespace rnqnx::fabric
