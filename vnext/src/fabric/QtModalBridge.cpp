#include "react-native-qnx/fabric/QtModalBridge.h"

#include <QFocusEvent>
#include <QSet>

#include <algorithm>
#include <utility>
#include <vector>

namespace rnqnx::fabric {

namespace {
// Non-owning registration, used only on the Qt GUI owner thread. Filtering by
// window keeps independent surfaces separate; QPointers tolerate item teardown.
std::vector<QPointer<QtModalBridge>>& activeModals() {
  static std::vector<QPointer<QtModalBridge>> bridges;
  return bridges;
}
}  // namespace

QString QtModalBridge::modalObjectName() {
  return QStringLiteral("rnqnxModal");
}

QtModalBridge::QtModalBridge(
    QQuickItem& modal,
    std::function<void()> onRequestClose,
    std::function<void()> onShow,
    QQuickItem* focusScope)
    : QObject(&modal),
      modal_(modal),
      focusScope_(focusScope),
      onRequestClose_(std::move(onRequestClose)),
      onShow_(std::move(onShow)) {
  connect(&modal_, SIGNAL(requestClose()), this, SLOT(requestClose()));
  connect(&modal_, &QQuickItem::windowChanged, this, &QtModalBridge::windowChanged);
  if (modal_.window() != nullptr) {
    enter(*modal_.window());
  }
}

QtModalBridge::~QtModalBridge() {
  leave();
}

QtModalBridge* QtModalBridge::topModal(QQuickWindow* window) {
  const auto& bridges = activeModals();
  for (auto it = bridges.rbegin(); it != bridges.rend(); ++it) {
    if (*it != nullptr && (*it)->window_ == window) {
      return it->data();
    }
  }
  return nullptr;
}

bool QtModalBridge::inFocusScope(const QQuickItem* item) const {
  if (focusScope_ == nullptr) return true;
  for (; item != nullptr; item = item->parentItem()) {
    if (item == focusScope_) return true;
  }
  return false;
}

bool QtModalBridge::contains(const QQuickItem* item) const {
  for (; item != nullptr; item = item->parentItem()) {
    if (item == &modal_) {
      return true;
    }
  }
  return false;
}

void QtModalBridge::windowChanged(QQuickWindow* window) {
  leave();
  if (window != nullptr) {
    enter(*window);
  }
}

void QtModalBridge::enter(QQuickWindow& window) {
  window_ = &window;
  previousFocus_ = window.activeFocusItem();
  // Register before changing focus so lower modals cannot reclaim it.
  activeModals().emplace_back(this);
  connect(&window, &QQuickWindow::activeFocusItemChanged, this, &QtModalBridge::activeFocusChanged);
  modal_.forceActiveFocus();
  // Presented once: a later window change (reparenting) is not a second show.
  if (auto show = std::exchange(onShow_, nullptr)) {
    show();
  }
}

void QtModalBridge::leave() {
  watchFocus(nullptr);
  QQuickWindow* window = window_;
  const bool wasTop = window != nullptr && topModal(window) == this;
  auto previousFocus = previousFocus_;
  auto& bridges = activeModals();
  // If a covered modal closes first, its successor must inherit the original
  // restoration target rather than retain a pointer to a disappearing item.
  if (window != nullptr) {
    for (const auto& bridge : bridges) {
      if (bridge != nullptr && bridge != this && bridge->window_ == window &&
          contains(bridge->previousFocus_)) {
        bridge->previousFocus_ = previousFocus;
      }
    }
  }
  std::erase_if(bridges, [this](const auto& bridge) { return bridge == nullptr || bridge == this; });
  window_.clear();
  previousFocus_.clear();
  if (window == nullptr) {
    return;
  }
  disconnect(window, &QQuickWindow::activeFocusItemChanged, this, &QtModalBridge::activeFocusChanged);
  if (!wasTop) {
    return;
  }
  auto* next = topModal(window);
  if (previousFocus != nullptr && previousFocus->window() == window &&
      (next == nullptr || next->contains(previousFocus))) {
    previousFocus->forceActiveFocus();
  } else if (next != nullptr) {
    next->modal_.forceActiveFocus();
  }
}

void QtModalBridge::watchFocus(QQuickItem* item) {
  if (watchedFocus_ == item) {
    return;
  }
  if (watchedFocus_) {
    watchedFocus_->removeEventFilter(this);
  }
  watchedFocus_ = item;
  if (item) {
    item->installEventFilter(this);
  }
}

bool QtModalBridge::eventFilter(QObject* watched, QEvent* event) {
  if (event->type() != QEvent::FocusOut || watched != watchedFocus_ || !window_ ||
      topModal(window_) != this) {
    return false;
  }
  auto reason = static_cast<QFocusEvent*>(event)->reason();
  auto* target = window_->activeFocusItem();
  if (target == nullptr || contains(target) || !inFocusScope(target) ||
      (reason != Qt::TabFocusReason && reason != Qt::BacktabFocusReason)) {
    return false;
  }

  // Qt has selected a covered item but has not delivered its FocusIn yet.
  // Continue the normal focus chain in the same direction until it re-enters
  // the overlay. Child controls still handle their own Tab keys first.
  QSet<QQuickItem*> visited;
  while (target != nullptr && !visited.contains(target)) {
    visited.insert(target);
    target = target->nextItemInFocusChain(reason == Qt::TabFocusReason);
    if (target != nullptr && contains(target) && target->activeFocusOnTab()) {
      target->forceActiveFocus(reason);
      break;
    }
  }
  return false;
}

void QtModalBridge::activeFocusChanged() {
  if (window_ == nullptr || topModal(window_) != this) {
    watchFocus(nullptr);
    return;
  }
  QQuickItem* focused = window_->activeFocusItem();
  watchFocus(contains(focused) ? focused : nullptr);
  if (reclaiming_ || focused == nullptr || contains(focused) || !inFocusScope(focused)) {
    return;
  }
  reclaiming_ = true;
  modal_.forceActiveFocus();
  reclaiming_ = false;
}

void QtModalBridge::requestClose() {
  if (window_ != nullptr && topModal(window_) == this && onRequestClose_) {
    onRequestClose_();
  }
}

}  // namespace rnqnx::fabric
