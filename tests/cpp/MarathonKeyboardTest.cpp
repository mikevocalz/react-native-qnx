// Drives QGuiApplication::inputMethod() through a stand-in platform input
// context, the hook Qt's own input method tests use
// (QInputMethodPrivate::testContext), and checks the React Native Keyboard
// events MarathonKeyboard.hpp derives from it. On Marathon the context is
// Qt's Wayland text-input v2 one; here the test plays the compositor.

#include "MarathonKeyboard.hpp"

#include <QGuiApplication>
#include <QInputMethod>
#include <QInputMethodQueryEvent>
#include <QJsonObject>
#include <QObject>
#include <QRectF>
#include <QString>
#include <qpa/qplatforminputcontext.h>
#include <private/qinputmethod_p.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
int failures = 0;

void expect(bool condition, const char* what) {
  if (!condition) {
    std::fprintf(stderr, "FAIL %s\n", what);
    ++failures;
  }
}

// What a compositor tells the client over input_panel_state.
class FakeInputContext final : public QPlatformInputContext {
 public:
  bool isValid() const override { return true; }
  bool isInputPanelVisible() const override { return visible_; }
  QRectF keyboardRect() const override { return rect_; }
  void showInputPanel() override { ++showRequests; }
  void hideInputPanel() override { ++hideRequests; }

  // In the order qtbase 6.11.1 qwaylandtextinputv2.cpp handles
  // zwp_text_input_v2.input_panel_state: visibility is stored and signalled
  // before the rectangle is stored and signalled. Then the event loop runs,
  // as it does after a Wayland event is dispatched.
  void panelState(bool visible, const QRectF& rect) {
    if (visible != visible_) {
      visible_ = visible;
      emitInputPanelVisibleChanged();
    }
    if (rect != rect_) {
      rect_ = rect;
      emitKeyboardRectChanged();
    }
    QCoreApplication::processEvents();
  }

  int showRequests = 0;
  int hideRequests = 0;

 private:
  bool visible_ = false;
  QRectF rect_;
};

struct Emitted {
  std::string name;
  QJsonObject payload;
};

QJsonObject end(const Emitted& event) { return event.payload.value("endCoordinates").toObject(); }

bool frameIs(const Emitted& event, double x, double y, double w, double h) {
  const QJsonObject frame = end(event);
  return frame.value("screenX").toDouble() == x && frame.value("screenY").toDouble() == y &&
         frame.value("width").toDouble() == w && frame.value("height").toDouble() == h;
}

// Answers Qt::ImEnabled the way a focused TextInput does, or does not.
class FocusTarget final : public QObject {
 public:
  explicit FocusTarget(bool acceptsInput) : acceptsInput_(acceptsInput) {}
  bool event(QEvent* event) override {
    if (event->type() == QEvent::InputMethodQuery) {
      auto* query = static_cast<QInputMethodQueryEvent*>(event);
      query->setValue(Qt::ImEnabled, acceptsInput_);
      query->accept();
      return true;
    }
    return QObject::event(event);
  }

 private:
  bool acceptsInput_;
};

void observerEmitsShowResizeAndHide(FakeInputContext& context) {
  QRectF surface(0.0, 0.0, 390.0, 785.0);
  std::vector<Emitted> events;
  rnqnx::marathon::KeyboardObserver observer(
      qGuiApp->inputMethod(), [&surface] { return surface; },
      [&events](const char* name, const QJsonObject& payload) { events.push_back({name, payload}); });

  // The panel opens over the bottom of the window.
  context.panelState(true, QRectF(0.0, 485.0, 390.0, 300.0));
  expect(observer.shown(), "observer reports the keyboard shown");
  expect(events.size() == 2, "opening emits two events");
  if (events.size() == 2) {
    expect(events[0].name == "keyboardWillShow", "first event is keyboardWillShow");
    expect(events[1].name == "keyboardDidShow", "second event is keyboardDidShow");
    expect(frameIs(events[1], 0.0, 485.0, 390.0, 300.0), "keyboardDidShow carries the panel rectangle");
    const QJsonObject start = events[1].payload.value("startCoordinates").toObject();
    expect(start.value("screenY").toDouble() == 785.0 && start.value("height").toDouble() == 0.0,
           "startCoordinates is the closed keyboard at the window's bottom edge");
    expect(events[1].payload.value("duration").toInt(-1) == 0, "duration is 0");
    expect(events[1].payload.value("easing").toString() == "keyboard", "easing is keyboard");
  }

  // The shell switches to a taller layout.
  events.clear();
  context.panelState(true, QRectF(0.0, 445.0, 390.0, 340.0));
  expect(events.size() == 1 && events[0].name == "keyboardDidShow",
         "a new rectangle while open emits one keyboardDidShow");
  if (!events.empty()) expect(frameIs(events[0], 0.0, 445.0, 390.0, 340.0), "the resize carries the new rectangle");

  // The same state again is not an event.
  events.clear();
  observer.update();
  expect(events.empty(), "an unchanged panel emits nothing");

  // The panel closes. Qt Wayland reports visibility first, then the rectangle.
  context.panelState(false, QRectF(0.0, 445.0, 390.0, 340.0));
  expect(!observer.shown(), "observer reports the keyboard hidden");
  expect(events.size() == 2, "closing emits two events");
  if (events.size() == 2) {
    expect(events[0].name == "keyboardWillHide", "first event is keyboardWillHide");
    expect(events[1].name == "keyboardDidHide", "second event is keyboardDidHide");
    expect(frameIs(events[1], 0.0, 785.0, 390.0, 0.0), "a hidden keyboard is a zero-height frame at the bottom");
  }
  events.clear();
  context.panelState(false, QRectF());
  expect(events.empty(), "the rectangle clearing after the hide emits nothing");

  // A shell that resizes the window reports no rectangle. The keyboard still
  // counts as shown, and covers nothing of the resized window.
  context.panelState(true, QRectF());
  expect(events.size() == 2 && events[1].name == "keyboardDidShow", "an unknown rectangle still shows");
  if (events.size() == 2) expect(frameIs(events[1], 0.0, 785.0, 390.0, 0.0), "an unknown rectangle covers nothing");
  events.clear();
  surface = QRectF(0.0, 0.0, 390.0, 485.0);
  observer.update();
  expect(events.size() == 1 && frameIs(events[0], 0.0, 485.0, 390.0, 0.0),
         "the frame follows the resized surface's bottom edge");

  // A rectangle partly outside the surface is clipped to it.
  events.clear();
  context.panelState(true, QRectF(-10.0, 400.0, 410.0, 200.0));
  expect(events.size() == 1 && frameIs(events[0], 0.0, 400.0, 390.0, 85.0),
         "the rectangle is clipped to the surface");

  // A surface below a 40 px title bar: the frame is relative to the surface.
  events.clear();
  surface = QRectF(0.0, 40.0, 390.0, 745.0);
  context.panelState(true, QRectF(0.0, 485.0, 390.0, 300.0));
  expect(events.size() == 1 && frameIs(events[0], 0.0, 445.0, 390.0, 300.0),
         "window coordinates become surface coordinates");
  context.panelState(false, QRectF());
}

void focusRequestsShowAndHide(FakeInputContext& context) {
  rnqnx::marathon::KeyboardFocusRequests requests(qGuiApp->inputMethod());
  FocusTarget field(true);
  FocusTarget otherField(true);
  FocusTarget view(false);
  context.showRequests = 0;
  context.hideRequests = 0;

  // Through the application's own signal, as the host wires it.
  emit qGuiApp->focusObjectChanged(&field);
  expect(context.showRequests == 1, "focusing a field asks for the panel");
  expect(context.hideRequests == 0, "focusing a field does not hide");

  emit qGuiApp->focusObjectChanged(&otherField);
  expect(context.showRequests == 2, "moving to another field asks again");
  expect(context.hideRequests == 0, "moving between fields does not hide");

  emit qGuiApp->focusObjectChanged(&view);
  expect(context.hideRequests == 1, "leaving every field hides the panel");

  emit qGuiApp->focusObjectChanged(nullptr);
  expect(context.hideRequests == 1, "no field to leave, no second hide");
  expect(context.showRequests == 2, "a view never asks for the panel");

  emit qGuiApp->focusObjectChanged(&field);
  emit qGuiApp->focusObjectChanged(nullptr);
  expect(context.showRequests == 3 && context.hideRequests == 2, "focus going nowhere hides the panel");
}

void endFrameRules() {
  using rnqnx::marathon::keyboardEndFrame;
  const QRectF surface(0, 0, 400, 800);
  const auto hidden = keyboardEndFrame(false, QRectF(0, 500, 400, 300), surface);
  expect(hidden.screenY == 800 && hidden.height == 0 && hidden.width == 400, "hidden ignores the rectangle");
  const auto outside = keyboardEndFrame(true, QRectF(0, 900, 400, 300), surface);
  expect(outside.screenY == 800 && outside.height == 0, "a rectangle below the window covers nothing");
}
}  // namespace

int main(int argc, char** argv) {
  qputenv("QT_QPA_PLATFORM", "offscreen");
  QGuiApplication app(argc, argv);
  FakeInputContext context;
  QInputMethodPrivate::get(qGuiApp->inputMethod())->testContext = &context;
  expect(!qGuiApp->inputMethod()->isVisible(), "the stand-in context starts hidden");

  endFrameRules();
  observerEmitsShowResizeAndHide(context);
  focusRequestsShowAndHide(context);

  QInputMethodPrivate::get(qGuiApp->inputMethod())->testContext = nullptr;
  if (failures != 0) return EXIT_FAILURE;
  std::puts("MarathonKeyboardTest passed");
  return EXIT_SUCCESS;
}
