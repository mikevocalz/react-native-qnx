#pragma once

#include "Verdict.h"

#include <QJsonObject>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QVulkanInstance>
#include <QtGui/qvulkanfunctions.h>

#if !QT_CONFIG(vulkan)
#error "RNQNX_ENABLE_VULKAN needs a Vulkan-enabled Qt build"
#endif

namespace rnqnx::gpu {

inline bool createVulkanInstance(QVulkanInstance &instance) {
  const auto api = instance.supportedApiVersion();
  if (api.majorVersion() < 1 || (api.majorVersion() == 1 && api.minorVersion() < 1))
    return false;
  instance.setApiVersion(QVersionNumber(1, static_cast<int>(
      requestedMinor(api.majorVersion(), api.minorVersion()))));
  return instance.create();
}

// Called directly on the Qt render thread. Only value data leaves this
// function. Qt owns the Vulkan instance, device and queue for this scene graph
// generation.
inline Verdict inspectDevice(QQuickWindow &window, QJsonObject &details) {
  using Interface = QSGRendererInterface;
  auto *renderer = window.rendererInterface();
  const bool vulkan = renderer && renderer->graphicsApi() == Interface::Vulkan;
  details = QJsonObject{{"vulkan", vulkan}};
  if (!vulkan)
    return Verdict::WrongBackend;

  auto resource = [&](Interface::Resource id) {
    return renderer->getResource(&window, id);
  };
  auto *instance = static_cast<QVulkanInstance *>(
      resource(Interface::VulkanInstanceResource));
  auto *physical = static_cast<VkPhysicalDevice *>(
      resource(Interface::PhysicalDeviceResource));
  auto *device = static_cast<VkDevice *>(resource(Interface::DeviceResource));
  auto *queue =
      static_cast<VkQueue *>(resource(Interface::CommandQueueResource));
  if (!physical || !*physical || !device || !*device || !instance ||
      !instance->isValid() || !instance->functions())
    return Verdict::MissingDevice;
  if (!queue || !*queue)
    return Verdict::MissingQueue;

  VkPhysicalDeviceProperties props{};
  instance->functions()->vkGetPhysicalDeviceProperties(*physical, &props);
  const auto major = VK_VERSION_MAJOR(props.apiVersion);
  const auto minor = VK_VERSION_MINOR(props.apiVersion);
  details.insert("device", QString::fromUtf8(props.deviceName));
  details.insert("api", QStringLiteral("%1.%2").arg(major).arg(minor));
  details.insert("vendorId", static_cast<qint64>(props.vendorID));
  details.insert("deviceId", static_cast<qint64>(props.deviceID));
  details.insert("driverVersion", static_cast<qint64>(props.driverVersion));
  details.insert("deviceType", static_cast<int>(props.deviceType));
  return classify(true, true, props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU,
                  major, minor);
}
} // namespace rnqnx::gpu
