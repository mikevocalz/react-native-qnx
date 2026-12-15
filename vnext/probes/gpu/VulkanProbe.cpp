#include "QtVulkanDevice.h"

#include <QColor>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QQuickGraphicsConfiguration>
#include <QTimer>

#include <cstdio>

using rnqnx::gpu::Verdict;

namespace {
int report(Verdict result, bool swapped, QJsonObject details = {}) {
  const auto platform = QGuiApplication::platformName();
#ifdef Q_OS_QNX
  if (result == Verdict::Ready && platform != QStringLiteral("qnx"))
    result = Verdict::WrongPlatform;
#endif
  details.insert("platform", platform);
  details.insert("qt", QString::fromLatin1(qVersion()));
  details.insert("swapped", swapped);
  details.insert("pass", rnqnx::gpu::passed(result, swapped));
  details.insert("verdict", static_cast<int>(result));
  details.insert("reason", QString::fromLatin1(rnqnx::gpu::name(result)));
  std::puts(QJsonDocument(details).toJson(QJsonDocument::Compact).constData());
  if (result == Verdict::SceneGraphError)
    return 2;
  if (result == Verdict::Timeout)
    return 4;
  return rnqnx::gpu::passed(result, swapped) ? 0 : 3;
}
} // namespace

int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
  Verdict result = Verdict::Pending;
  QJsonObject details;
  // Some QPA plugins cannot create a Vulkan instance. Fail before Qt Quick
  // tries to create a swapchain with no usable platform instance.
  QVulkanInstance instance;
  instance.setApiVersion(QVersionNumber(1, 1));
  instance.setExtensions(
      QQuickGraphicsConfiguration::preferredInstanceExtensions());
  if (!instance.create()) {
    const QJsonObject failure{
        {"instanceError", static_cast<int>(instance.errorCode())}};
    return report(Verdict::MissingDevice, false, failure);
  }
  QQuickWindow window;
  window.setVulkanInstance(&instance);
  window.resize(320, 240);
  window.setColor(QColor(16, 112, 192));

  // Both direct callbacks run on the render thread. Copy the first frame's
  // metadata before handing it back to the application thread.
  QObject::connect(
      &window, &QQuickWindow::beforeRendering, &window,
      [&] { result = rnqnx::gpu::inspectDevice(window, details); },
      Qt::DirectConnection);
  QObject::connect(
      &window, &QQuickWindow::frameSwapped, &window,
      [&] {
        QMetaObject::invokeMethod(
            &app,
            [result, details] {
              QCoreApplication::exit(report(result, true, details));
            },
            Qt::QueuedConnection);
      },
      Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
  QObject::connect(
      &window, &QQuickWindow::sceneGraphError, &app,
      [](QQuickWindow::SceneGraphError, const QString &message) {
        QCoreApplication::exit(report(Verdict::SceneGraphError, false,
                                      QJsonObject{{"error", message}}));
      },
      Qt::QueuedConnection);
  QTimer::singleShot(10000, &app, [] {
    QCoreApplication::exit(report(Verdict::Timeout, false));
  });
  window.show();
  return app.exec();
}
