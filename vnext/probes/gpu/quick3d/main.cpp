#include "../QtVulkanDevice.h"

#include <QColor>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QQuickGraphicsConfiguration>
#include <QQuickView>
#include <QTimer>
#include <QUrl>

#include <cstdio>

namespace {
using rnqnx::gpu::Verdict;

int report(QJsonObject details, const char *reason, int code) {
  details.insert("pass", code == 0);
  details.insert("reason", QString::fromLatin1(reason));
  details.insert("platform", QGuiApplication::platformName());
  details.insert("qt", QString::fromLatin1(qVersion()));
  details.insert("renderer", QStringLiteral("Qt Quick 3D"));
  std::puts(QJsonDocument(details).toJson(QJsonDocument::Compact).constData());
  return code;
}

int checkFrame(QQuickView &view, Verdict verdict, QJsonObject details) {
  details.insert("swapped", true);
#ifdef Q_OS_QNX
  if (QGuiApplication::platformName() != QStringLiteral("qnx"))
    return report(details, "wrong-platform", 3);
#endif
  if (verdict != Verdict::Ready)
    return report(details, rnqnx::gpu::name(verdict), 3);

  // Read back on the GUI thread only, after the render thread completed.
  const QImage image = view.grabWindow();
  if (image.width() < 16 || image.height() < 16)
    return report(details, "empty-readback", 5);
  const QColor center = image.pixelColor(image.width() / 2, image.height() / 2);
  const QColor corner = image.pixelColor(2, 2);
  details.insert("center", center.name(QColor::HexArgb));
  details.insert("corner", corner.name(QColor::HexArgb));
  if (center.green() < 220 || center.red() > 32 || center.blue() > 32 ||
      center.alpha() < 240 || corner.green() > 80 || corner.alpha() < 240)
    return report(details, "unexpected-pixels", 5);
  return report(details, "cube-readback", 0);
}
} // namespace

int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
  Verdict verdict = Verdict::Pending;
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
    return report(failure, "instance-creation", 3);
  }
  QQuickView view;
  view.setVulkanInstance(&instance);
  view.setResizeMode(QQuickView::SizeRootObjectToView);
  view.setSource(QUrl(QStringLiteral("qrc:/gpu/Cube.qml")));
  if (view.status() != QQuickView::Ready)
    return report({}, "scene-load", 1);

  QObject::connect(
      &view, &QQuickWindow::sceneGraphError, &app,
      [](QQuickWindow::SceneGraphError, const QString &message) {
        QCoreApplication::exit(
            report(QJsonObject{{"error", message}}, "scene-graph", 2));
      },
      Qt::QueuedConnection);
  QObject::connect(
      &view, &QQuickWindow::beforeRendering, &view,
      [&] { verdict = rnqnx::gpu::inspectDevice(view, details); },
      Qt::DirectConnection);
  QObject::connect(
      &view, &QQuickWindow::frameSwapped, &view,
      [&] {
        QMetaObject::invokeMethod(
            &app,
            [&view, verdict, details] {
              QCoreApplication::exit(checkFrame(view, verdict, details));
            },
            Qt::QueuedConnection);
      },
      Qt::ConnectionType(Qt::DirectConnection | Qt::SingleShotConnection));
  QTimer::singleShot(10000, &app,
                     [] { QCoreApplication::exit(report({}, "timeout", 4)); });
  view.show();
  return app.exec();
}
