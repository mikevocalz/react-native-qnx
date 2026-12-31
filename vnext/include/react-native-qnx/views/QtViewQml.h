// SPDX-License-Identifier: MIT
#pragma once

namespace rnqnx::views {

/// QML source of the item a React Native View mounts as: an Item with a
/// decoration Rectangle for the background, the corner radii and a uniform
/// border. A border whose edges differ is drawn by QtBorderEdgesItem on top
/// of it (QtQuickMountingLayer::updateStyle).
const char* viewQml();

}  // namespace rnqnx::views
