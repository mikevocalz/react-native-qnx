#pragma once

// The one place a text fragment's font becomes a QFont.
//
// React Native measures a paragraph in this platform's TextLayoutManager
// (vnext/src/text/QtTextLayoutManager.cpp) and the mounting layer paints it on
// a Qt Quick `Text` item (QtQuickMountingLayer::updateText). Both build their
// QFont here, and the rich-text CSS for a mixed-style paragraph is written from
// the same description, so a font is never measured with one set of
// attributes and painted with another.
//
// This header is free of React Native types, like QtQuickMountingLayer.h; the
// conversion from facebook::react::TextAttributes is TextAttributesFont.h.

#include <QFont>
#include <QString>

namespace rnqnx::fabric {

/// The font attributes of one text fragment, in React Native's units.
struct TextFont {
  /// React Native's `fontFamily` as written; resolveFontFamily() maps it to
  /// the family Qt registered. Empty keeps Qt's default family.
  QString family;
  /// `fontSize` in pixels. Zero or less keeps Qt's default size.
  float pixelSize{0.0F};
  /// `fontWeight` on the CSS 1..1000 scale, which is QFont::Weight's scale in
  /// Qt 6. Zero keeps Qt's default weight.
  int weight{0};
  /// `fontStyle: 'italic'`.
  bool italic{false};
  /// `letterSpacing` in pixels, added after every character.
  float letterSpacing{0.0F};
  /// `textDecorationLine` underline and line-through.
  bool underline{false};
  bool strikeOut{false};
};

/// Maps a requested family to the family name Qt registered for it, loading a
/// bundled `<family>.ttf`, `.otf` or `.ttc` from the application's
/// `assets/fonts` or `fonts` directory, or a system font directory, the first
/// time the family is asked for. Returns \a requested when no file matches.
/// Safe to call from the JavaScript thread that measures text and from the GUI
/// thread that paints it.
QString resolveFontFamily(const QString& requested);

/// The QFont for \a font, starting from Qt's default font.
///
/// A whole-number size is set in pixels. QFont has no fractional pixel size, so
/// any other size is set in points at Qt's default font resolution, rounded to
/// the half point Qt Quick's `Text` rounds point sizes to
/// (qquicktext.cpp, QQuickText::setFont), so the item paints the size that was
/// measured.
QFont makeQFont(const TextFont& font);

/// The same font as CSS declarations in the subset Qt's rich text reads
/// (font-size, font-weight, font-style, font-family, letter-spacing,
/// text-decoration), joined with ';'. The result is plain CSS and still needs
/// HTML escaping to go inside a `style="..."` attribute.
QString textFontCss(const TextFont& font);

}  // namespace rnqnx::fabric
