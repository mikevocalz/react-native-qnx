#include "react-native-qnx/fabric/NitroHybridViews.h"

#include "react-native-qnx/views/QtExtraItems.h"

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/mounting/ShadowView.h>

#include <QString>

#include <atomic>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace rnqnx::fabric {
namespace {

// Written by registerNitroHybridView until the renderer first reads it, then
// immutable. Readers pass through closed() (acquire) before touching `views`
// or `byName`, so every reader sees the complete table.
struct Registry {
  std::mutex mutex;
  std::atomic<bool> closed{false};
  std::vector<NitroHybridView> views;
  std::unordered_map<std::string_view, const NitroHybridView*> byName;
};

Registry& registry() {
  static Registry instance;
  return instance;
}

const Registry& closedRegistry() {
  auto& instance = registry();
  if (!instance.closed.load(std::memory_order_acquire)) {
    const std::lock_guard lock(instance.mutex);
    if (!instance.closed.load(std::memory_order_relaxed)) {
      // `views` no longer grows, so the name views and pointers stay valid.
      for (const auto& view : instance.views) instance.byName.emplace(view.componentName, &view);
      instance.closed.store(true, std::memory_order_release);
    }
  }
  return instance;
}

void requireValid(const NitroHybridView& view) {
  if (view.componentName.empty()) {
    throw std::logic_error("NITRO_VIEW_INVALID: a Nitro HybridView needs a component name");
  }
  if (view.descriptor.constructor == nullptr || view.descriptor.name == nullptr ||
      view.componentName != view.descriptor.name) {
    throw std::logic_error("NITRO_VIEW_INVALID: " + view.componentName +
                           " does not match its component descriptor's name");
  }
  if (!view.createItem || !view.applyProps) {
    throw std::logic_error("NITRO_VIEW_INVALID: " + view.componentName +
                           " needs an item factory and a props callback");
  }
}

}  // namespace

void registerNitroHybridView(NitroHybridView view) {
  auto& instance = registry();
  const std::lock_guard lock(instance.mutex);
  if (instance.closed.load(std::memory_order_relaxed)) {
    throw std::logic_error("NITRO_VIEW_REGISTRY_CLOSED: register " + view.componentName +
                           " before the React host and mutation adapter are created");
  }
  requireValid(view);
  for (const auto& existing : instance.views) {
    if (existing.componentName == view.componentName) {
      throw std::logic_error("NITRO_VIEW_DUPLICATE: " + view.componentName + " is already registered");
    }
  }
  // The item half lives in rnqnx_views_qt, which cannot see Fabric types.
  if (!views::registerRuntimeItemFactory(QString::fromStdString(view.componentName), view.createItem)) {
    throw std::logic_error("NITRO_VIEW_DUPLICATE: " + view.componentName +
                           " already has a Qt Quick item factory");
  }
  instance.views.push_back(std::move(view));
}

std::vector<std::string> nitroHybridViewNames() {
  std::vector<std::string> names;
  for (const auto& view : closedRegistry().views) names.push_back(view.componentName);
  return names;
}

void addNitroHybridViewDescriptors(facebook::react::ComponentDescriptorProviderRegistry& providers) {
  for (const auto& view : closedRegistry().views) providers.add(view.descriptor);
}

bool applyNitroHybridViewProps(QQuickItem* item, const facebook::react::ShadowView& view) {
  if (item == nullptr || view.componentName == nullptr || view.props == nullptr) return false;
  const auto& byName = closedRegistry().byName;
  const auto entry = byName.find(view.componentName);
  return entry != byName.end() && entry->second->applyProps(item, *view.props);
}

}  // namespace rnqnx::fabric
