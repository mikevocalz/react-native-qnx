#pragma once

namespace rnqnx::views {
class QtQuickItemFactory;
}
namespace rnqnx::fabric {
class ShadowViewMutationAdapter;
}

namespace rnqnx::embed {

/// Registers the Qt Quick types for React Native's core components (View,
/// Text, Image, ScrollView, TextInput, ActivityIndicator, Switch) with
/// `factory`. Every type imports `QtQuick` only, so it loads on a Qt image that
/// has Qt Quick and none of the optional QML modules.
void registerCoreViewTypes(views::QtQuickItemFactory& factory);

/// Maps React Native's component names to the types `registerCoreViewTypes`
/// registers. `Paragraph` draws as `Text` and `SafeAreaView` as `View`.
void mapCoreComponents(fabric::ShadowViewMutationAdapter& adapter);

}  // namespace rnqnx::embed
