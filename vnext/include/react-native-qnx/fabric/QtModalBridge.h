#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

#include <functional>

namespace rnqnx::fabric {

/// Gives a React Native Modal its keyboard behaviour on a Qt Quick surface.
///
/// The most recently opened modal in a window owns its keyboard focus. Focus
/// outside that modal returns to it, including focus in a covered modal, so
/// Tab and clicks on the covered app cannot take the keyboard. The item that
/// had focus before the modal opened gets it back when the modal leaves the
/// window. The item's `requestClose()` signal (Escape, from its Qt Quick Keys
/// handler) calls `onRequestClose`, which sends onRequestClose to JavaScript.
/// `onShow` runs once, the first time the modal is in a window, which is when
/// it is presented on this host (there is no open animation).
///
/// The bridge is parented to the modal item and dies with it.
class QtModalBridge final : public QObject {
  Q_OBJECT

 public:
  /// `modal` must declare a `requestClose()` signal and the object name
  /// returned by `modalObjectName()`. `focusScope` is the React surface's root:
  /// focus that moves elsewhere in it is taken back, focus that leaves it (to
  /// another part of a host application's scene) is not. Null means the whole
  /// window.
  QtModalBridge(
      QQuickItem& modal,
      std::function<void()> onRequestClose,
      std::function<void()> onShow = {},
      QQuickItem* focusScope = nullptr);
  ~QtModalBridge() override;

  static QString modalObjectName();

 private Q_SLOTS:
  void windowChanged(QQuickWindow* window);
  void activeFocusChanged();
  void requestClose();

 private:
  bool eventFilter(QObject* watched, QEvent* event) override;
  void watchFocus(QQuickItem* item);
  void enter(QQuickWindow& window);
  void leave();
  static QtModalBridge* topModal(QQuickWindow* window);
  bool contains(const QQuickItem* item) const;
  bool inFocusScope(const QQuickItem* item) const;

  QQuickItem& modal_;
  QPointer<QQuickItem> focusScope_;
  std::function<void()> onRequestClose_;
  std::function<void()> onShow_;
  QPointer<QQuickWindow> window_;
  QPointer<QQuickItem> previousFocus_;
  QPointer<QQuickItem> watchedFocus_;
  bool reclaiming_{false};
};

}  // namespace rnqnx::fabric
