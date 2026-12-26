#ifdef NDEBUG
#undef NDEBUG
#endif
#include "QtDocuments.h"
#include <QGuiApplication>
#include <QQuickItem>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <cassert>

namespace {
struct Event {
  int id;
  QString kind;
  QString message;
  QList<rnqnx::documents::LocalFile> files;
};
} // namespace

class TestWindow : public QQuickWindow { public: using QQuickWindow::event; };
int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  TestWindow window;
  window.resize(640,480);
  window.show();
  QCoreApplication::processEvents();
  QQmlEngine engine;
  QList<Event> events;
  using rnqnx::documents::QtDocuments;
  QtDocuments docs(engine, *window.contentItem(), [&](int tag) { return tag == 7 ? window.contentItem() : nullptr; });
  docs.setDeliver([&](int id, const QString& kind, const QString& message,
                      const QList<rnqnx::documents::LocalFile>& files) {
    events.append({id, kind, message, files});
  });
  const QUrl file = QUrl::fromLocalFile("/tmp/test photo.png");
  const auto list = QtDocuments::localFiles({file, QUrl("file://server/share"), QUrl("https://example.org")});
  assert(list.size() == 1 && list.first().uri == "file:///tmp/test%20photo.png" &&
         list.first().name == "test photo.png" && list.first().mimeType == "image/png");
  docs.attach(3, 9);
  assert(events.last().kind == "error" && events.last().id == 3);
  docs.attach(4, 7);
  QMimeData data;
  data.setUrls({file});
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
  const QPointF position(12, 12);
#else
  const QPoint position(12, 12);
#endif
  QDragEnterEvent enter(position, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
  window.event(&enter);
  QDropEvent drop({12, 12}, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
  window.event(&drop);
  assert(events.last().files == list);
  assert(events.size() == 3 && events[1].kind == "enter" && events.last().kind == "drop");
  docs.detach(4);
  docs.pick(5, true);
  QCoreApplication::processEvents();
  assert(events.size() == 3 && docs.inputShield().isVisible());
  docs.pick(6, false);
  assert(events.last().id == 6 && events.last().kind == "error");
  docs.cancelPick(5);
  assert(!docs.inputShield().isVisible());
  docs.pick(7, false);
  assert(events.size() == 4);
  docs.cancelPick(7);
  const auto before = events.size();
  for (int id = 100; id < 100 + QtDocuments::kMaxDropTargets; ++id) docs.attach(id, 7);
  assert(events.size() == before);
  docs.attach(999, 7);
  assert(events.size() == before + 1 && events.last().id == 999 && events.last().kind == "error");
  docs.detach(100);
  docs.attach(1000, 7);
  assert(events.size() == before + 1);
  // The JS runtime is gone: the picker closes and every drop target goes.
  docs.pick(1001, false);
  QCoreApplication::processEvents();
  assert(docs.inputShield().isVisible());
  docs.reset();
  assert(!docs.inputShield().isVisible());
  const auto afterReset = events.size();
  for (int id = 2000; id < 2000 + QtDocuments::kMaxDropTargets; ++id) docs.attach(id, 7);
  assert(events.size() == afterReset);
}
