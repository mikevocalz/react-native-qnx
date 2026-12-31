// SPDX-License-Identifier: MIT
#pragma once

#include <MarathonMedia/EditRecipe.hpp>

#include <QImage>

namespace rnqnx::embedhost {

/// Applies `recipe` to `source` (RGBA8888) and returns a new image: crop, then
/// clockwise quarter turns, then the mirror, then exposure, contrast, warmth
/// and the filter, then a scale down so the longer side is at most `maxEdge`
/// (0 keeps the size). Never scales up. Pure: safe on any thread, and
/// `source` is not changed.
QImage applyRecipe(const QImage& source, const margelo::nitro::marathon::EditRecipe& recipe, int maxEdge);

}  // namespace rnqnx::embedhost
