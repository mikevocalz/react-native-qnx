#ifdef NDEBUG
#undef NDEBUG
#endif
#include "QtDocuments.h"
#include <QGuiApplication>
#include <QQuickItem>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <cassert>

class TestWindow : public QQuickWindow { public: using QQuickWindow::event; };
int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  TestWindow window;
  window.resize(640,480);
  window.show();
  QCoreApplication::processEvents();
  QQmlEngine engine;
  QList<QJsonObject> events;
  using rnqnx::documents::QtDocuments;
  QtDocuments docs(engine, window, [&](int tag) { return tag == 7 ? window.contentItem() : nullptr; },
      [&](const QByteArray& json) { events.append(QJsonDocument::fromJson(json).object()); });
  const QUrl file = QUrl::fromLocalFile("/tmp/test photo.png");
  const auto list = QtDocuments::localFiles({file, QUrl("file://server/share"), QUrl("https://example.org")});
  assert(list.size() == 1 && list.first().toObject()["uri"] == "file:///tmp/test%20photo.png");
  docs.command("attach", 3, 9, false);
  assert(events.last()["kind"] == "error");
  docs.command("attach", 4, 7, false);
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
  assert(events.last()["files"].toArray() == list);
  assert(events.size() == 3 && events[1]["kind"] == "enter" && events.last()["kind"] == "drop");
  docs.command("detach", 4, 0, false);
  docs.command("pick", 5, 0, true);
  QCoreApplication::processEvents();
  assert(events.size() == 3 && docs.inputShield().isVisible());
  docs.command("pick", 6, 0, false);
  assert(events.last()["id"] == 6 && events.last()["kind"] == "error");
  docs.command("cancel", 5, 0, false);
  assert(!docs.inputShield().isVisible());
  docs.command("pick", 7, 0, false);
  assert(events.size() == 4);
  docs.command("cancel", 7, 0, false);
}
