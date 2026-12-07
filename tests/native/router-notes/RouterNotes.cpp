// External Qt test driver. The relocated runner loads this only when requested.
// All actions go through the window's pointer and keyboard event handlers.
#include <QElapsedTimer>
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>
#include <QTimer>
#include <QUuid>
#include <cstdio>

namespace {
bool visibleAtCenter(QQuickItem* item) {
  if (!item->window() || !item->isVisible() || item->boundingRect().isEmpty()) return false;
  const QPointF scene = item->mapToScene(item->boundingRect().center());
  if (!QRectF(QPointF(), item->window()->size()).contains(scene)) return false;
  for (auto* parent = item; parent; parent = parent->parentItem()) {
    if (parent->opacity() <= 0 ||
        (parent->clip() && !parent->contains(parent->mapFromScene(scene)))) return false;
  }
  return true;
}

QQuickItem* findItem(QQuickItem* root, const char* property, const QString& value,
                     const char* type = nullptr, bool visibleOnly = true) {
  if ((!type || root->inherits(type)) && root->property(property).toString() == value &&
      (!visibleOnly || visibleAtCenter(root))) return root;
  for (auto* child : root->childItems()) {
    if (auto* match = findItem(child, property, value, type, visibleOnly)) return match;
  }
  return nullptr;
}

class NotesRun final : public QObject {
 public:
  NotesRun() {
    elapsed_.start();
    poll_.setInterval(50);
    poll_.setSingleShot(true);
    QObject::connect(&poll_, &QTimer::timeout, this, [this] {
      const auto previous = step_;
      const bool running = advance();
      if (previous != step_) std::fprintf(stderr, "Notes: %s\n", stepName());
      if (running) poll_.start();
    });
    poll_.start();
  }

 private:
  enum class Step { Home, Drawer, Editor, Type, ReviewTab, Review, Cleared };
  Step step_{Step::Home};
  QByteArray note_ = "note" + QUuid::createUuid().toByteArray(QUuid::Id128).left(12);
  const bool clearBeforeChecking_ = qEnvironmentVariableIntValue("RNQNX_NOTES_CLEAR") == 1;
  QElapsedTimer elapsed_;
  QTimer poll_;

  const char* stepName() const {
    switch (step_) {
      case Step::Home: return "waiting for Home";
      case Step::Drawer: return "choosing Notes from the drawer";
      case Step::Editor: return "focusing the draft editor";
      case Step::Type: return "typing in the focused editor";
      case Step::ReviewTab: return "opening the Review tab";
      case Step::Review: return "reading the reviewed note";
      case Step::Cleared: return "checking the cleared note";
    }
    return "unknown";
  }

  void click(QQuickItem* item) {
    QTest::mouseClick(item->window(), Qt::LeftButton, Qt::NoModifier,
                      item->mapToScene(item->boundingRect().center()).toPoint());
  }

  bool finish(QQuickWindow* window, int code, const char* result) {
    const QString path = qEnvironmentVariable("RNQNX_NOTES_SCREENSHOT");
    if (window && !path.isEmpty() && !window->grabWindow().save(path)) {
      std::fprintf(stderr, "Could not save Notes screenshot\n");
      code = 1;
    }
    std::fprintf(stderr, "RNQNX_NOTES %s step=%s\n", result, stepName());
    QCoreApplication::exit(code);
    return false;
  }

  bool advance() {
    QQuickWindow* window = nullptr;
    for (auto* candidate : QGuiApplication::topLevelWindows()) {
      window = qobject_cast<QQuickWindow*>(candidate);
      if (window && window->isVisible()) break;
      window = nullptr;
    }
    if (elapsed_.elapsed() > 60000) return finish(window, 1, "timeout");
    if (!window) return true;
    auto* root = window->contentItem();
    switch (step_) {
      case Step::Home:
        if (findItem(root, "text", "The first tab.", "QQuickText")) {
          if (auto* item = findItem(root, "accessibilityLabel", "Open navigation drawer")) {
            click(item);
            step_ = Step::Drawer;
          }
        }
        break;
      case Step::Drawer:
        if (auto* item = findItem(root, "accessibilityLabel", "Notes")) {
          click(item);
          step_ = Step::Editor;
        }
        break;
      case Step::Editor:
        // JsDrawer unmounts its rows after the exit animation. Until then its panel
        // can intercept a tap even though the destination is already mounted.
        if (findItem(root, "accessibilityLabel", "Notes", nullptr, false)) break;
        if (auto* item = findItem(root, "placeholderText", "Write a note")) {
          click(item);
          step_ = Step::Type;
        }
        break;
      case Step::Type:
        if (auto* focus = window->activeFocusItem(); focus && focus->inherits("QQuickTextInput")) {
          for (const char key : note_) QTest::keyClick(window, key);
          step_ = Step::ReviewTab;
        }
        break;
      case Step::ReviewTab:
        if (findItem(root, "text", QString::fromLatin1(note_), "QQuickTextInput")) {
          if (auto* item = findItem(root, "accessibilityLabel", "Review tab")) {
            click(item);
            step_ = Step::Review;
          }
        }
        break;
      case Step::Review:
      case Step::Cleared:
        if (auto* reset = findItem(root, "accessibilityLabel", "Reset draft")) {
          // Search the Review screen's own static text. The Draft editor may still be mounted.
          auto* content = reset->parentItem();
          if (!content) break;
          if (step_ == Step::Review && clearBeforeChecking_) {
            click(reset);
            step_ = Step::Cleared;
            break;
          }
          if (step_ == Step::Cleared &&
              !findItem(content, "text", "Your draft is empty.", "QQuickText")) break;
          if (findItem(content, "text", QString::fromLatin1(note_), "QQuickText"))
            return finish(window, 0, "review-matched");
          if (findItem(content, "text", "Your draft is empty.", "QQuickText"))
            return finish(window, 3, "review-missing-draft");
        }
        break;
    }
    return true;
  }
};
}  // namespace

class RouterNotesPlugin final : public QGenericPlugin {
  Q_OBJECT
  Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "keys.json")
 public:
  QObject* create(const QString&, const QString&) override { return new NotesRun; }
};

#include "RouterNotes.moc"
