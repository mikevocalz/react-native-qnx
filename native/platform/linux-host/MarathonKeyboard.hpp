#pragma once

// Marathon-Shell's software keyboard, seen from a Qt Wayland client.
//
// Qt's Wayland client prefers zwp_text_input_v2 over v3 (qtbase 6.11.1,
// src/plugins/platforms/wayland/qwaylanddisplay.cpp, checkTextInputProtocol),
// and Marathon-Shell serves both. Over v2 the client asks for the panel with
// show_input_panel / hide_input_panel, and the compositor answers with
// input_panel_state(visible, x, y, width, height). Qt turns that answer into
// QInputMethod::visibleChanged and QInputMethod::keyboardRectangleChanged
// (qwaylandtextinputv2.cpp, zwp_text_input_v2_input_panel_state). The
// rectangle is in window coordinates and is empty when the shell does not
// say where the keyboard is. The shell resizes a native app's window instead
// (Marathon-Shell MarathonShell.qml appKeyboardInset) unless the app's desktop
// entry has X-Marathon-MakesRoomForKeyboard=true, which `project
// marathon-entry` writes: then the window keeps its size and the shell
// reports the covered part, in the window's own pixels (mikevocalz/
// Marathon-Shell PR #29).
//
// KeyboardObserver turns those signals into React Native's Keyboard events.
// KeyboardFocusRequests asks for the panel when an input field takes focus
// and gives it back when focus leaves every input field. Qt's Wayland input
// context enables text input per window, not per field, so focus moving from
// a field to a plain view inside the same window does not hide the panel by
// itself (qwaylandinputcontext.cpp, setFocusObject).

#include <QGuiApplication>
#include <QInputMethod>
#include <QInputMethodQueryEvent>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QRectF>

#include <functional>
#include <utility>

namespace rnqnx::marathon {

/// React Native's KeyboardMetrics: where the keyboard is, in the window's
/// logical pixels (the units the RN surface lays out in).
struct KeyboardFrame {
  double screenX{0.0};
  double screenY{0.0};
  double width{0.0};
  double height{0.0};

  friend bool operator==(const KeyboardFrame&, const KeyboardFrame&) = default;
};

/// The part of the React Native surface the keyboard covers, relative to the
/// surface. `keyboard` and `surface` are both in window coordinates, the
/// space QInputMethod::keyboardRectangle uses. A hidden keyboard, an unknown
/// rectangle or one outside the surface all give a zero-height frame at the
/// surface's bottom edge, which is what React Native reports on Android for a
/// closed keyboard and what leaves KeyboardAvoidingView at zero offset.
inline KeyboardFrame keyboardEndFrame(bool visible, const QRectF& keyboard, const QRectF& surface) {
  const QRectF covered = visible ? keyboard.intersected(surface) : QRectF();
  if (covered.isEmpty()) return {0.0, surface.height(), surface.width(), 0.0};
  return {covered.x() - surface.x(), covered.y() - surface.y(), covered.width(), covered.height()};
}

inline QJsonObject keyboardFrameJson(const KeyboardFrame& frame) {
  return QJsonObject{{QStringLiteral("screenX"), frame.screenX},
                     {QStringLiteral("screenY"), frame.screenY},
                     {QStringLiteral("width"), frame.width},
                     {QStringLiteral("height"), frame.height}};
}

/// The payload of a keyboardWill/DidShow/Hide event. Duration 0 tells
/// KeyboardAvoidingView not to start a LayoutAnimation: the shell animates
/// its own panel and the client is not told how long that takes.
inline QJsonObject keyboardEventPayload(const KeyboardFrame& start, const KeyboardFrame& end) {
  return QJsonObject{{QStringLiteral("startCoordinates"), keyboardFrameJson(start)},
                     {QStringLiteral("endCoordinates"), keyboardFrameJson(end)},
                     {QStringLiteral("duration"), 0},
                     {QStringLiteral("easing"), QStringLiteral("keyboard")},
                     {QStringLiteral("isEventFromThisApp"), true}};
}

class KeyboardObserver final : public QObject {
 public:
  /// The React Native surface's rectangle in window coordinates.
  using SurfaceRect = std::function<QRectF()>;
  /// Called with the event name and its payload, on the GUI thread.
  using Sink = std::function<void(const char* event, const QJsonObject& payload)>;

  KeyboardObserver(QInputMethod* inputMethod, SurfaceRect surfaceRect, Sink sink,
                   QObject* parent = nullptr)
      : QObject(parent),
        inputMethod_(inputMethod),
        surfaceRect_(std::move(surfaceRect)),
        sink_(std::move(sink)) {
    if (inputMethod_ == nullptr) return;
    last_ = currentFrame(false);
    connect(inputMethod_, &QInputMethod::visibleChanged, this, &KeyboardObserver::schedule);
    connect(inputMethod_, &QInputMethod::keyboardRectangleChanged, this, &KeyboardObserver::schedule);
  }

  /// One input_panel_state event changes visibility and then the rectangle,
  /// each with its own signal (qwaylandtextinputv2.cpp). Reading on the first
  /// signal would report an opening keyboard with the previous, empty
  /// rectangle. Both signals land here and are read once, after the Wayland
  /// event has been handled, on this object's (the GUI) thread.
  void schedule() {
    if (pending_) return;
    pending_ = true;
    QMetaObject::invokeMethod(
        this,
        [this] {
          pending_ = false;
          update();
        },
        Qt::QueuedConnection);
  }

  /// Re-reads the panel state. Also call it when the surface is resized: with
  /// an unknown rectangle the reported frame follows the surface's bottom edge.
  void update() {
    if (inputMethod_ == nullptr || !sink_) return;
    const bool visible = inputMethod_->isVisible();
    const KeyboardFrame next = currentFrame(visible);
    const KeyboardFrame previous = last_;
    if (visible && !shown_) {
      shown_ = true;
      last_ = next;
      sink_("keyboardWillShow", keyboardEventPayload(previous, next));
      sink_("keyboardDidShow", keyboardEventPayload(previous, next));
    } else if (visible && next != previous) {
      // Android reports a height change of an open keyboard as another
      // keyboardDidShow; KeyboardAvoidingView and Keyboard.metrics() read it.
      last_ = next;
      sink_("keyboardDidShow", keyboardEventPayload(previous, next));
    } else if (!visible && shown_) {
      shown_ = false;
      last_ = next;
      sink_("keyboardWillHide", keyboardEventPayload(previous, next));
      sink_("keyboardDidHide", keyboardEventPayload(previous, next));
    } else if (!visible) {
      last_ = next;
    }
  }

  [[nodiscard]] bool shown() const { return shown_; }

 private:
  [[nodiscard]] KeyboardFrame currentFrame(bool visible) const {
    const QRectF surface = surfaceRect_ ? surfaceRect_() : QRectF();
    return keyboardEndFrame(visible, inputMethod_->keyboardRectangle(), surface);
  }

  QPointer<QInputMethod> inputMethod_;
  SurfaceRect surfaceRect_;
  Sink sink_;
  bool shown_{false};
  bool pending_{false};
  KeyboardFrame last_{};
};

/// True when `object` takes text from an input method, asked the way Qt's own
/// input contexts ask (QPlatformInputContext::inputMethodAccepted).
inline bool acceptsInputMethod(QObject* object) {
  if (object == nullptr) return false;
  QInputMethodQueryEvent query(Qt::ImEnabled);
  QCoreApplication::sendEvent(object, &query);
  return query.value(Qt::ImEnabled).toBool();
}

class KeyboardFocusRequests final : public QObject {
 public:
  explicit KeyboardFocusRequests(QInputMethod* inputMethod, QObject* parent = nullptr)
      : QObject(parent), inputMethod_(inputMethod) {
    connect(qGuiApp, &QGuiApplication::focusObjectChanged, this,
            &KeyboardFocusRequests::focusObjectChanged);
  }

  /// A field that takes focus from code (TextInput.focus(), autoFocus) gets
  /// the panel as a tapped one does. Focus that leaves every field, as
  /// Keyboard.dismiss() and TextInput.blur() do, gives it back.
  void focusObjectChanged(QObject* focus) {
    if (inputMethod_ == nullptr) return;
    const bool accepts = acceptsInputMethod(focus);
    if (accepts) {
      inputMethod_->show();
    } else if (inputField_) {
      inputMethod_->hide();
    }
    inputField_ = accepts;
  }

 private:
  QPointer<QInputMethod> inputMethod_;
  bool inputField_{false};
};

}  // namespace rnqnx::marathon
