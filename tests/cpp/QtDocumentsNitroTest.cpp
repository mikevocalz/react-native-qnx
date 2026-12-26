// The QnxDocuments Nitro v1 class in a real QtReactHost, with JavaScript on
// the GUI thread and on its own thread (ADR-0021): construction, drop events,
// attach failures, a pick that is cancelled, a second concurrent pick, removal
// and teardown. Host evidence only; no file dialog is driven by a user.
#include "QnxDocumentsBackend.hpp"
#include "QnxNitroRuntime.hpp"
#include "QtDocumentServices.h"
#include "QtDocuments.h"
#include "QtNitroDispatcher.hpp"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMimeData>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
using rnqnx::runtime::QtReactHost;

class TestWindow : public QQuickWindow {
 public:
  using QQuickWindow::event;
};

void require(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

void dropFileOnto(TestWindow& window, const QUrl& file) {
  QMimeData data;
  data.setUrls({file});
  const QPointF point(12, 12);
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
  QDragEnterEvent enter(point, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
#else
  QDragEnterEvent enter(point.toPoint(), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
#endif
  window.event(&enter);
  QDropEvent drop(point, Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
  window.event(&drop);
}

// A host that never installs the document services (the default build, and
// Marathon): construction names the missing feature.
void notInstalled() {
  QQmlEngine engine;
  QQuickWindow window;
  rnqnx::views::QtQuickItemFactory factory(engine);
  rnqnx::fabric::QtQuickMountingLayer layer(factory, *window.contentItem(), 1);
  rnqnx::fabric::ShadowViewMutationAdapter adapter(layer);
  QtReactHost host(adapter);
  rnqnx::nitro::installQnxNitroRuntime(
      host.runtime(), std::make_shared<rnqnx::nitro::QtNitroDispatcher>(host.taskQueue()));
  require(host.evaluate(R"JS(
    globalThis.failure = '';
    try { new (NitroModulesProxy.getHybridClass('QnxDocuments'))(); }
    catch (error) { failure = error.message; }
  )JS", "qt-documents-not-installed.js"), host.lastError().toStdString());
  auto& rt = host.runtime();
  const auto failure = rt.global().getProperty(rt, "failure").asString(rt).utf8(rt);
  require(failure.find("DOCUMENTS_UNAVAILABLE:") != std::string::npos,
          "construction without installed services: " + failure);
}

void exercise(bool jsThread) {
  const std::string mode = jsThread ? "JS thread: " : "GUI thread: ";
  QQmlEngine engine;
  TestWindow window;
  window.resize(320, 240);
  window.show();
  QQuickItem dropView(window.contentItem());
  dropView.setSize({200, 100});
  // Declared before the host so they outlive it, as in the playground.
  rnqnx::runtime::QueuedCallTarget gui;
  rnqnx::documents::QtDocuments documents(engine, *window.contentItem(),
      [&dropView](int tag) { return tag == 7 ? &dropView : nullptr; });
  const auto services = rnqnx::documents::makeDocumentServices(documents, gui);
  rnqnx::views::QtQuickItemFactory factory(engine);
  rnqnx::fabric::QtQuickMountingLayer layer(factory, *window.contentItem(), 1);
  rnqnx::fabric::ShadowViewMutationAdapter adapter(layer);
  {
    QtReactHost host(adapter, QtReactHost::Options{.jsThread = jsThread});
    std::shared_ptr<rnqnx::nitro::QnxDocumentsBackend> backend;
    host.runOnJsThread([&] {
      auto dispatcher = std::make_shared<rnqnx::nitro::QtNitroDispatcher>(host.taskQueue());
      rnqnx::nitro::installQnxNitroRuntime(host.runtime(), dispatcher);
      backend = rnqnx::nitro::installQnxDocuments(dispatcher, services);
    });
    host.addTeardownHook([backend] { backend->teardown(); });

    const auto evaluate = [&](const char* source) {
      if (!host.evaluate(source, "qt-documents-nitro-test.js"))
        throw std::runtime_error(mode + host.lastError().toStdString());
    };
    const auto read = [&](const char* expression) {
      std::string value;
      host.runOnJsThread([&] {
        auto& rt = host.runtime();
        value = rt.global().getProperty(rt, expression).toString(rt).utf8(rt);
      });
      return value;
    };
    const auto pumpUntil = [&](const std::function<bool()>& condition, const std::string& what) {
      QElapsedTimer timer;
      timer.start();
      while (!condition() && timer.elapsed() < 5000) {
        host.pumpEvents();
        QCoreApplication::processEvents();
      }
      require(condition(), mode + what);
    };

    evaluate(R"JS(
      globalThis.check = (ok, message) => { if (!ok) throw new Error(message); };
      const QnxDocuments = NitroModulesProxy.getHybridClass('QnxDocuments');
      globalThis.docs = new QnxDocuments();
      globalThis.log = [];
      globalThis.target = docs.addDropTarget(7, (kind, message, names, uris, types) => {
        log.push(kind === 'drop' ? 'drop ' + names[0] + ' ' + uris[0] + ' ' + types[0] : kind);
      });
      docs.addDropTarget(9, (kind, message) => log.push('missing ' + kind + ': ' + message));
      let invalid = '';
      try { docs.addDropTarget(1.5, () => {}); } catch (error) { invalid = error.message; }
      // Nitro prefixes a synchronous throw with the method name.
      check(invalid.includes('INVALID_ARGUMENT: '), 'a fractional tag was accepted: ' + invalid);
      globalThis.logText = '';
      globalThis.sync = () => { logText = log.join('|'); };
    )JS");
    const auto logText = [&] {
      evaluate("sync();");
      return read("logText");
    };
    pumpUntil([&] { return logText().find("missing error: No mounted view") != std::string::npos; },
              "an attach to a missing view did not report an error");

    dropFileOnto(window, QUrl::fromLocalFile(QStringLiteral("/tmp/test photo.png")));
    pumpUntil([&] { return logText().find("drop ") != std::string::npos; },
              "a drop did not reach the JavaScript listener");
    require(logText().find("enter|drop test photo.png file:///tmp/test%20photo.png image/png") !=
                std::string::npos,
            mode + "drop events or metadata wrong: " + logText());

    // One picker at a time; cancelPicks() resolves this object's pick to [].
    evaluate(R"JS(
      globalThis.picked = 'pending';
      globalThis.busy = 'pending';
      docs.pick(true).then(files => { picked = 'files:' + files.length; }, e => { picked = e.message; });
    )JS");
    pumpUntil([&] { return documents.inputShield().isVisible(); }, "the picker did not open");
    evaluate(R"JS(
      docs.pick(false).then(() => { busy = 'resolved'; }, e => { busy = e.message; });
    )JS");
    pumpUntil([&] { return read("busy") != "pending"; }, "a second pick did not settle");
    require(read("busy").find("DOCUMENT_PICK_FAILED: Another document picker is open") != std::string::npos,
            mode + "second pick: " + read("busy"));
    evaluate("docs.cancelPicks(); docs.cancelPicks();");
    pumpUntil([&] { return read("picked") != "pending" && !documents.inputShield().isVisible(); },
              "a cancelled pick did not settle or close the picker");
    require(read("picked") == "files:0", mode + "cancelled pick: " + read("picked"));

    // A removed target gets nothing more; removing twice is harmless.
    evaluate("docs.removeDropTarget(target); docs.removeDropTarget(target); log.length = 0;");
    pumpUntil([&] { return !dropView.childItems().size(); }, "the drop target item stayed");
    dropFileOnto(window, QUrl::fromLocalFile(QStringLiteral("/tmp/other.txt")));
    for (int i = 0; i < 20; ++i) {
      host.pumpEvents();
      QCoreApplication::processEvents();
    }
    require(logText().empty(), mode + "a removed target still delivered: " + logText());

    // Left attached for teardown to release.
    evaluate("docs.addDropTarget(7, () => { log.push('late'); });");
    pumpUntil([&] { return dropView.childItems().size() == 1; }, "the second attach did not run");
  }
  // The runtime is gone: its teardown removed the target, and a late drop
  // reaches no JavaScript.
  for (int i = 0; i < 20 && !dropView.childItems().isEmpty(); ++i) QCoreApplication::processEvents();
  require(dropView.childItems().isEmpty(), mode + "teardown left a drop target attached");
  dropFileOnto(window, QUrl::fromLocalFile(QStringLiteral("/tmp/after.txt")));
  QCoreApplication::processEvents();
}
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  try {
    exercise(false);
    exercise(true);
    notInstalled();
    std::cout << "QT_DOCUMENTS_NITRO_OK drops pick cancel busy removal teardown not-installed gui-thread js-thread\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "QT_DOCUMENTS_NITRO_FAIL " << error.what() << '\n';
    return 1;
  }
}
