#pragma once

// Nitro HybridViews on the Qt Quick renderer (RNQNX_ENABLE_NITRO_HYBRID_VIEWS).
//
// nitrogen generates the shared C++ props, shadow node and component
// descriptor of a HybridView, but it refuses a C++ view implementation
// ("HybridViews require Swift or Kotlin view implementation"). A package that
// wants its view on QNX or Marathon writes the props/descriptor in the shape
// nitrogen generates (margelo::nitro::ViewComponentDescriptor over
// nitro::ReactProp fields) plus a QQuickItem, and registers the pair here
// before the React host starts.
//
// The registry is Nitro-free: it stores a Fabric descriptor provider, an item
// factory and a props callback. The props arrive through the ShadowView, as on
// iOS, so Nitro's Android-only ViewPropsHolderState route is not used.

#include <react/renderer/componentregistry/ComponentDescriptorProvider.h>
#include <react/renderer/core/Props.h>

#include <functional>
#include <string>
#include <vector>

class QQuickItem;

namespace facebook::react {
class ComponentDescriptorProviderRegistry;
struct ShadowView;
}  // namespace facebook::react

namespace rnqnx::fabric {

/// One Nitro HybridView: the Fabric half and the Qt Quick half.
struct NitroHybridView {
  /// The Fabric component name. For a nitrogen view this is the name its JS
  /// passes to `getHostComponent(name, ...)`, for example
  /// "camera.PreviewView"; React Native uses it unchanged as the component
  /// name. It must equal the descriptor's `ConcreteShadowNode::Name()`.
  std::string componentName;
  /// `concreteComponentDescriptorProvider<Descriptor>()`.
  facebook::react::ComponentDescriptorProvider descriptor{};
  /// Creates the view's item on the GUI thread. The mounting layer owns it.
  std::function<QQuickItem*(QQuickItem* parent)> createItem;
  /// Applies a props snapshot to a mounted item on the GUI thread, on Create
  /// and on every Update. Returns false when the item or props are not this
  /// view's types.
  std::function<bool(QQuickItem* item, const facebook::react::Props& props)> applyProps;
};

/// Registers \a view. Call it before the first React host, mutation adapter or
/// component registry is created; the registry closes the first time any of
/// them reads it.
///
/// Throws std::logic_error whose message starts with a stable code:
/// - "NITRO_VIEW_REGISTRY_CLOSED:" the renderer already read the registry.
/// - "NITRO_VIEW_DUPLICATE:" a view with this component name is registered.
/// - "NITRO_VIEW_INVALID:" an empty name, a missing callback, or a name that
///   differs from the descriptor's.
void registerNitroHybridView(NitroHybridView view);

/// Builds the registration for a descriptor whose shadow node uses \a Props,
/// with an item type \a Item constructed from its parent item. \a apply
/// receives the typed item and props.
template <typename Descriptor, typename Item, typename Props>
NitroHybridView makeNitroHybridView(std::function<void(Item& item, const Props& props)> apply) {
  NitroHybridView view;
  view.componentName = Descriptor::ConcreteShadowNode::Name();
  view.descriptor = facebook::react::concreteComponentDescriptorProvider<Descriptor>();
  view.createItem = [](QQuickItem* parent) -> QQuickItem* { return new Item(parent); };
  view.applyProps = [apply = std::move(apply)](QQuickItem* item, const facebook::react::Props& props) {
    auto* typedItem = dynamic_cast<Item*>(item);
    const auto* typedProps = dynamic_cast<const Props*>(&props);
    if (typedItem == nullptr || typedProps == nullptr) return false;
    apply(*typedItem, *typedProps);
    return true;
  };
  return view;
}

// The extra-component hooks (fabric/QtExtraComponents.cpp). Each closes the
// registry on first use.

/// Registered component names, in registration order.
std::vector<std::string> nitroHybridViewNames();
/// Adds every registered descriptor to \a registry.
void addNitroHybridViewDescriptors(facebook::react::ComponentDescriptorProviderRegistry& registry);
/// Applies \a view's props to its item. False for an unregistered name or a
/// type mismatch.
bool applyNitroHybridViewProps(QQuickItem* item, const facebook::react::ShadowView& view);

}  // namespace rnqnx::fabric
