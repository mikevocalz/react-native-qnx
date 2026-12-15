#include "Verdict.h"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTimer>
#include <QVulkanFunctions>
#include <QVulkanInstance>

#include <cstdio>

#if !QT_CONFIG(vulkan)
#error "RNQNX_ENABLE_VULKAN needs a Vulkan-enabled Qt build"
#endif

using rnqnx::gpu::Verdict;

int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
  Verdict result = Verdict::Pending;
  QJsonObject details;
  QQuickWindow window;
  window.resize(320, 240);
  window.setColor(QColor(16, 112, 192));

  // These direct callbacks run sequentially on the scene graph thread. Never
  // retain Vulkan handles past the frame, or destroy Qt-owned resources.
  QObject::connect(
      &window, &QQuickWindow::beforeRendering, &window,
      [&] {
        auto *renderer = window.rendererInterface();
        const bool vulkan =
            renderer->graphicsApi() == QSGRendererInterface::Vulkan;
        details = QJsonObject{{"vulkan", vulkan}};
        result = Verdict::WrongBackend;
        if (!vulkan)
          return;
        auto *physical = static_cast<VkPhysicalDevice *>(renderer->getResource(
            &window, QSGRendererInterface::PhysicalDeviceResource));
        auto *device = static_cast<VkDevice *>(renderer->getResource(
            &window, QSGRendererInterface::DeviceResource));
        auto *instance = window.vulkanInstance();
        result = Verdict::MissingDevice;
        if (!physical || !*physical || !device || !*device || !instance ||
            !instance->isValid())
          return;
        VkPhysicalDeviceProperties props{};
        instance->functions()->vkGetPhysicalDeviceProperties(*physical, &props);
        const auto major = VK_VERSION_MAJOR(props.apiVersion);
        const auto minor = VK_VERSION_MINOR(props.apiVersion);
        details.insert("device", QString::fromUtf8(props.deviceName));
        details.insert("api", QStringLiteral("%1.%2").arg(major).arg(minor));
        details.insert("vendorId", static_cast<qint64>(props.vendorID));
        details.insert("deviceId", static_cast<qint64>(props.deviceID));
        result = rnqnx::gpu::classify(
            true, true, props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU, major,
            minor);
      },
      Qt::DirectConnection);
  QObject::connect(
      &window, &QQuickWindow::frameSwapped, &window,
      [&] {
        QMetaObject::invokeMethod(
            &app,
            [result, details] {
              auto record = details;
              record.insert("platform", QGuiApplication::platformName());
              record.insert("swapped", true);
              record.insert("pass", rnqnx::gpu::passed(result, true));
              record.insert("verdict", static_cast<int>(result));
              std::puts(QJsonDocument(record)
                            .toJson(QJsonDocument::Compact)
                            .constData());
              QCoreApplication::exit(rnqnx::gpu::passed(result, true) ? 0 : 3);
            },
            Qt::QueuedConnection);
      },
      Qt::DirectConnection);
  QObject::connect(
      &window, &QQuickWindow::sceneGraphError, &app,
      [](QQuickWindow::SceneGraphError, const QString &message) {
        std::fprintf(stderr, "scene graph: %s\n", qPrintable(message));
        QCoreApplication::exit(2);
      },
      Qt::QueuedConnection);
  QTimer::singleShot(10000, &app, [] {
    std::fputs("No Qt frame swap within 10s\n", stderr);
    QCoreApplication::exit(4);
  });
  window.show();
  return app.exec();
}
