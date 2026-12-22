#pragma once

// React Native's per-fragment text attributes as this platform's TextFont.
//
// Used by both the TextLayoutManager that measures a paragraph
// (vnext/src/text/QtTextLayoutManager.cpp) and the adapter that hands the
// paragraph to the mounting layer (ShadowViewMutationAdapter.cpp), so the two
// read the same fields the same way. Field names and units are React Native
// 0.88.1's: ReactCommon/react/renderer/attributedstring/TextAttributes.h and
// primitives.h.

#include "react-native-qnx/fabric/QtTextFont.h"

#include <react/renderer/attributedstring/TextAttributes.h>
#include <react/renderer/attributedstring/primitives.h>

#include <QString>

#include <cmath>

namespace rnqnx::fabric {

/// The font of one fragment. Attributes React Native leaves unset (NaN sizes,
/// empty optionals) keep Qt's defaults.
inline TextFont textFontFromAttributes(
    const facebook::react::TextAttributes& attributes) {
  using facebook::react::FontStyle;
  using facebook::react::TextDecorationLineType;

  TextFont font;
  font.family = QString::fromStdString(attributes.fontFamily);
  if (std::isfinite(attributes.fontSize) && attributes.fontSize > 0) {
    font.pixelSize = static_cast<float>(attributes.fontSize);
  }
  if (attributes.fontWeight.has_value()) {
    font.weight = static_cast<int>(*attributes.fontWeight);
  }
  font.italic = attributes.fontStyle.has_value() &&
      *attributes.fontStyle == FontStyle::Italic;
  if (std::isfinite(attributes.letterSpacing)) {
    font.letterSpacing = static_cast<float>(attributes.letterSpacing);
  }
  if (attributes.textDecorationLineType.has_value()) {
    const TextDecorationLineType line = *attributes.textDecorationLineType;
    font.underline = line == TextDecorationLineType::Underline ||
        line == TextDecorationLineType::UnderlineStrikethrough;
    font.strikeOut = line == TextDecorationLineType::Strikethrough ||
        line == TextDecorationLineType::UnderlineStrikethrough;
  }
  return font;
}

/// React Native's `lineHeight` in pixels, or zero when it is unset. Qt Quick's
/// `Text` applies one line height to the whole item, so measuring and painting
/// both take it from a paragraph's first text fragment.
inline float fixedLineHeight(const facebook::react::TextAttributes& attributes) {
  if (std::isfinite(attributes.lineHeight) && attributes.lineHeight > 0) {
    return static_cast<float>(attributes.lineHeight);
  }
  return 0.0F;
}

}  // namespace rnqnx::fabric
