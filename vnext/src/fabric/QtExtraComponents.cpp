#include "react-native-qnx/fabric/QtExtraComponents.h"

#include <react/renderer/mounting/ShadowView.h>

#include <unordered_map>
#include <utility>

#if RNQNX_ENABLE_QT_RNSVG
#include "react-native-qnx/fabric/QtRnsvgBridge.h"
#endif
#if RNQNX_ENABLE_QT_NATIVE_UI || RNQNX_ENABLE_QT_EXPO_IMAGE
#include "react-native-qnx/fabric/QtNativeUiBridge.h"
#endif
#if RNQNX_ENABLE_QT_VIDEO
#include "react-native-qnx/fabric/QtVideoBridge.h"
#endif
#if RNQNX_ENABLE_NITRO_HYBRID_VIEWS
#include "react-native-qnx/fabric/NitroHybridViews.h"
#endif

namespace rnqnx::fabric {
#if RNQNX_ENABLE_RIVE
ExtraComponentSet riveComponents();
#endif
namespace {

// The one list. A feature appears here once, behind its own switch.
std::vector<ExtraComponentSet> buildSets() {
  std::vector<ExtraComponentSet> sets;
#if RNQNX_ENABLE_QT_RNSVG
  sets.push_back(ExtraComponentSet{
      "react-native-svg",
      &rnsvgComponentNames,
      &addRnsvgComponentDescriptors,
      [](QQuickItem* item, const facebook::react::ShadowView& view) {
        return applyRnsvgProps(item, view);
      },
      nullptr});
#endif
#if RNQNX_ENABLE_QT_NATIVE_UI
  sets.push_back(ExtraComponentSet{
      "qt-native-ui",
      &nativeUiComponentNames,
      &addNativeUiComponentDescriptors,
      &applyNativeUiProps,
      nullptr});
#endif
#if RNQNX_ENABLE_QT_EXPO_IMAGE
  sets.push_back(ExtraComponentSet{
      "expo-image",
      &expoImageComponentNames,
      &addExpoImageComponentDescriptors,
      &applyExpoImageProps,
      &dispatchExpoImageCommand});
#endif
#if RNQNX_ENABLE_QT_VIDEO
  sets.push_back(ExtraComponentSet{
      "qt-video", &videoComponentNames, &addVideoComponentDescriptors, &applyVideoProps, nullptr});
#endif
#if RNQNX_ENABLE_RIVE
  sets.push_back(riveComponents());
#endif
#if RNQNX_ENABLE_NITRO_HYBRID_VIEWS
  // Registered at run time by Nitro packages; reading the names closes the
  // registry (fabric/NitroHybridViews.h).
  sets.push_back(ExtraComponentSet{"nitro-hybrid-views",
                                   &nitroHybridViewNames,
                                   &addNitroHybridViewDescriptors,
                                   &applyNitroHybridViewProps,
                                   nullptr});
#endif
  return sets;
}

}  // namespace

const std::vector<ExtraComponentSet>& extraComponentSets() {
  static const std::vector<ExtraComponentSet> sets = buildSets();
  return sets;
}

namespace {

// Name -> owning set, built once: applyExtraComponentProps runs for every view
// mutation, so it must not rebuild name lists.
const std::unordered_map<std::string, const ExtraComponentSet*>& owners() {
  static const auto map = [] {
    std::unordered_map<std::string, const ExtraComponentSet*> built;
    for (const auto& set : extraComponentSets()) {
      for (auto& name : set.names()) {
        built.emplace(std::move(name), &set);
      }
    }
    return built;
  }();
  return map;
}

}  // namespace

std::vector<std::string> extraComponentNames() {
  std::vector<std::string> all;
  for (const auto& set : extraComponentSets()) {
    for (auto& name : set.names()) {
      all.push_back(std::move(name));
    }
  }
  return all;
}

void addExtraComponentDescriptors(facebook::react::ComponentDescriptorProviderRegistry& registry) {
  for (const auto& set : extraComponentSets()) {
    set.addDescriptors(registry);
  }
}

bool isExtraComponent(const std::string& componentName) {
  return owners().count(componentName) != 0;
}

bool applyExtraComponentProps(QQuickItem* item, const facebook::react::ShadowView& view) {
  if (item == nullptr || view.componentName == nullptr) {
    return false;
  }
  const auto owner = owners().find(view.componentName);
  return owner != owners().end() && owner->second->applyProps(item, view);
}

bool dispatchExtraComponentCommand(QQuickItem* item, const facebook::react::ShadowView& view,
                                   const std::string& command) {
  if (item == nullptr || view.componentName == nullptr) {
    return false;
  }
  const auto owner = owners().find(view.componentName);
  return owner != owners().end() && owner->second->dispatchCommand != nullptr &&
         owner->second->dispatchCommand(item, command);
}

}  // namespace rnqnx::fabric
