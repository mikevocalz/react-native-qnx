// This platform's TextLayoutManager, replacing React Native's generic C++ one.
//
// React Native selects a TextLayoutManager implementation per platform; the
// generic `platform/cxx` version does not measure at all — it returns
// `layoutConstraints.minimumSize`
// (textlayoutmanager/platform/cxx/.../TextLayoutManager.cpp:20-33), which
// collapses every `<Text>` to nothing unless an explicit size is set. Android
// and Apple each ship a real one, so this is ours, measured with Qt's text
// engine.
//
// The declaration is React Native's own header, unchanged: only the definitions
// are replaced, the same substitution Android and Apple perform.

#include <react/renderer/textlayoutmanager/TextLayoutManager.h>

#include "react-native-qnx/fabric/QtTextFont.h"
#include "react-native-qnx/fabric/TextAttributesFont.h"

#include <QFont>
#include <QFontMetricsF>
#include <QList>
#include <QPointF>
#include <QTextLayout>
#include <QTextOption>
#include <QString>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace facebook::react {

TextLayoutManager::TextLayoutManager(
    const std::shared_ptr<const ContextContainer>& contextContainer)
    : contextContainer_(contextContainer),
      textMeasureCache_(kSimpleThreadSafeCacheSizeCap) {}

TextMeasurement TextLayoutManager::measure(
    const AttributedStringBox& attributedStringBox,
    const ParagraphAttributes& paragraphAttributes,
    const TextLayoutContext& /*layoutContext*/,
    const LayoutConstraints& layoutConstraints) const {
  const auto& attributedString = attributedStringBox.getValue();

  // One string with a format range per fragment, so a paragraph with mixed
  // fonts measures correctly rather than as if it were uniform.
  QString text;
  QList<QTextLayout::FormatRange> formats;
  TextMeasurement::Attachments attachments;
  // Qt Quick's Text has one line height for the whole item, which the adapter
  // takes from the first text fragment; the measurement does the same.
  float lineHeight = 0.0F;
  bool firstTextFragment = true;

  for (const auto& fragment : attributedString.getFragments()) {
    if (fragment.isAttachment()) {
      // Inline views are laid out by Yoga, not measured here. A zero frame is
      // what React Native's generic manager reports and is honest: this
      // platform has no attachment support.
      attachments.push_back(
          TextMeasurement::Attachment{
              .frame = {.origin = {.x = 0, .y = 0}, .size = {.width = 0, .height = 0}},
              .isClipped = false});
      continue;
    }

    if (firstTextFragment) {
      firstTextFragment = false;
      lineHeight = rnqnx::fabric::fixedLineHeight(fragment.textAttributes);
    }

    const QString piece = QString::fromStdString(fragment.string);
    QTextLayout::FormatRange range;
    range.start = static_cast<int>(text.length());
    range.length = static_cast<int>(piece.length());
    // The same QFont the mounting layer paints this fragment with
    // (QtQuickMountingLayer::updateText and the rich-text CSS both come from
    // rnqnx::fabric::TextFont).
    range.format.setFont(rnqnx::fabric::makeQFont(
        rnqnx::fabric::textFontFromAttributes(fragment.textAttributes)));
    formats.append(range);
    text += piece;
  }

  if (text.isEmpty()) {
    return TextMeasurement{
        .size =
            {.width = layoutConstraints.minimumSize.width,
             .height = layoutConstraints.minimumSize.height},
        .attachments = attachments};
  }

  QTextLayout layout(text);
  layout.setFormats(formats);

  QTextOption option;
  option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
  layout.setTextOption(option);

  // React Native passes infinity for an unconstrained axis, which QTextLine
  // cannot use as a line width.
  const qreal availableWidth =
      std::isfinite(layoutConstraints.maximumSize.width)
      ? static_cast<qreal>(layoutConstraints.maximumSize.width)
      : std::numeric_limits<qreal>::max();

  const int lineLimit = paragraphAttributes.maximumNumberOfLines > 0
      ? paragraphAttributes.maximumNumberOfLines
      : std::numeric_limits<int>::max();

  qreal height = 0;
  qreal width = 0;
  int lines = 0;

  layout.beginLayout();
  while (lines < lineLimit) {
    QTextLine line = layout.createLine();
    if (!line.isValid()) {
      break;
    }
    line.setLineWidth(availableWidth);
    line.setPosition(QPointF(0, height));
    // A fixed line height replaces the natural one, as Qt Quick's Text does in
    // Text.FixedHeight mode (QQuickTextPrivate::setLineGeometry).
    height += lineHeight > 0.0F ? static_cast<qreal>(lineHeight) : line.height();
    width = std::max(width, line.naturalTextWidth());
    ++lines;
  }
  layout.endLayout();

  return TextMeasurement{
      .size =
          {.width = std::clamp(
               static_cast<Float>(width),
               layoutConstraints.minimumSize.width,
               layoutConstraints.maximumSize.width),
           .height = std::clamp(
               static_cast<Float>(height),
               layoutConstraints.minimumSize.height,
               layoutConstraints.maximumSize.height)},
      .attachments = attachments};
}

}  // namespace facebook::react
