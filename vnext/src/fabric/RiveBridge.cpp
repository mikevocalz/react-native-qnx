#include <RiveItem.h>
#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/components/RnqnxRive/ComponentDescriptors.h>
#include <react/renderer/mounting/ShadowView.h>

#include "react-native-qnx/fabric/QtExtraComponents.h"

namespace rnqnx::fabric {
namespace {
using namespace facebook::react;
using Item = views::RiveItem;
using Emitter = QnxRiveViewEventEmitter;

class Binding final : public QObject {
 public:
  explicit Binding(Item& item) : QObject(&item) {
    connect(&item, &Item::ready, this, [this](const QString& scene) {
      if (emitter) emitter->onRiveReady({scene.toStdString()});
    });
    connect(&item, &Item::failed, this, [this](const QString& message) {
      if (emitter) emitter->onRiveError({message.toStdString()});
    });
  }
  std::shared_ptr<const Emitter> emitter;
};

bool apply(QQuickItem* target, const ShadowView& view) {
  auto* item = qobject_cast<Item*>(target);
  auto* props = dynamic_cast<const QnxRiveViewProps*>(view.props.get());
  if (!item || !props) return false;
  Binding* binding = nullptr;
  for (auto* child : item->children()) {
    binding = dynamic_cast<Binding*>(child);
    if (binding) break;
  }
  if (!binding) binding = new Binding(*item);
  binding->emitter =
      std::dynamic_pointer_cast<const Emitter>(view.eventEmitter);
  item->configure(QString::fromStdString(props->source),
                  QString::fromStdString(props->artboard),
                  QString::fromStdString(props->animation),
                  QString::fromStdString(props->stateMachine),
                  QString::fromStdString(props->inputsJson), props->paused);
  item->fire(QString::fromStdString(props->triggerName),
             props->triggerSequence);
  return true;
}
}  // namespace

ExtraComponentSet riveComponents() {
  return {
      "rive",
      [] { return std::vector<std::string>{QnxRiveViewShadowNode::Name()}; },
      [](ComponentDescriptorProviderRegistry& registry) {
        registry.add(concreteComponentDescriptorProvider<
                     QnxRiveViewComponentDescriptor>());
      },
      &apply, nullptr};
}
}  // namespace rnqnx::fabric
