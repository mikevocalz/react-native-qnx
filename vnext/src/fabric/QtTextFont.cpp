#include "react-native-qnx/fabric/QtTextFont.h"

#include <QChar>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QScreen>
#include <QStandardPaths>
#include <QStringList>
#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <variant>

namespace rnqnx::fabric {
namespace {

// QFont::setPixelSize warns above this and the CSS parser clamps to it
// (qcssparser.cpp, setFontSizeFromValue).
constexpr float kMaxPixelSize = static_cast<float>((1 << 24) - 1);

struct PixelSize {
  int pixels{0};
};

struct PointSize {
  qreal points{0.0};
};

/// How a fragment's size reaches Qt: left at Qt's default, in whole pixels, or
/// in points for a fractional pixel size.
using FontSize = std::variant<std::monostate, PixelSize, PointSize>;

/// The resolution QFont converts point sizes with. Qt reads it from
/// qt_defaultDpiY() (qtbase/src/gui/text/qfont.cpp), which is private, so its
/// public inputs are read here: 96 under Qt::AA_Use96Dpi, otherwise the primary
/// screen's logical DPI rounded as QGuiApplicationPrivate::_q_updatePrimaryScreenDpis
/// rounds it, and 100 before a screen exists. Measuring and painting both go
/// through QFont, so an exact match only affects the absolute size, never
/// whether the two agree.
qreal defaultFontDpi() {
  if (QCoreApplication::testAttribute(Qt::AA_Use96Dpi)) {
    return 96.0;
  }
  if (const QScreen* screen = QGuiApplication::primaryScreen()) {
    const int dpi = qRound(screen->logicalDotsPerInchY());
    if (dpi > 0) {
      return static_cast<qreal>(dpi);
    }
  }
  return 100.0;
}

FontSize fontSizeFor(float pixelSize) {
  if (!std::isfinite(pixelSize) || pixelSize <= 0.0F) {
    return std::monostate{};
  }
  const float clamped = std::min(pixelSize, kMaxPixelSize);
  const float whole = std::round(clamped);
  if (whole == clamped) {
    return PixelSize{static_cast<int>(whole)};
  }
  // Qt Quick's Text keeps point sizes at half-point resolution
  // (QQuickText::setFont), so the size is rounded the same way here and the
  // measured font is the one the item ends up painting with.
  const qreal points =
      std::round(static_cast<qreal>(clamped) * 72.0 / defaultFontDpi() * 2.0) /
      2.0;
  return PointSize{std::max(points, static_cast<qreal>(0.5))};
}

// Directories searched for bundled/native font files, in addition to system
// font locations. Qt QNX deployments usually ship assets under the executable.
QStringList defaultFontSearchPaths() {
  QStringList paths;
  paths << QCoreApplication::applicationDirPath() + QStringLiteral("/assets/fonts");
  paths << QCoreApplication::applicationDirPath() + QStringLiteral("/fonts");
  for (const auto& path : QStandardPaths::standardLocations(
           QStandardPaths::FontsLocation)) {
    paths << path;
  }
  return paths;
}

// Loads the first font file whose name matches \a requested and returns the
// family Qt reports for it, or \a requested when no file loads.
QString loadFontFamily(const QString& requested) {
  const QStringList exts = {
      QStringLiteral(".ttf"),
      QStringLiteral(".otf"),
      QStringLiteral(".ttc"),
  };

  for (const auto& dir : defaultFontSearchPaths()) {
    if (!QDir(dir).exists()) {
      continue;
    }
    for (const auto& ext : exts) {
      const QString fileName = requested + ext;
      const QString lowerFileName = requested.toLower() + ext;
      for (const auto& name : {fileName, lowerFileName}) {
        const QString path = dir + QLatin1Char('/') + name;
        if (QFile::exists(path)) {
          const int id = QFontDatabase::addApplicationFont(path);
          if (id >= 0) {
            const QStringList families =
                QFontDatabase::applicationFontFamilies(id);
            if (!families.isEmpty()) {
              return families.first();
            }
          }
        }
      }
    }
  }
  return requested;
}

/// A CSS string literal Qt's style parser reads back as \a value.
///
/// A quote is escaped with a backslash, which QCss::Symbol::lexem removes. A
/// backslash itself cannot be written: QCss::Scanner::preprocess reads the
/// character after an escaping backslash as the start of a new escape, so it is
/// dropped, as are line breaks, which a CSS string cannot hold.
QString cssString(const QString& value) {
  QString quoted;
  quoted.reserve(value.size() + 2);
  quoted += QLatin1Char('"');
  for (const QChar c : value) {
    if (c == QLatin1Char('"')) {
      quoted += QStringLiteral("\\\"");
    } else if (
        c != QLatin1Char('\\') && c != QLatin1Char('\n') &&
        c != QLatin1Char('\r') && c != QLatin1Char('\f')) {
      quoted += c;
    }
  }
  quoted += QLatin1Char('"');
  return quoted;
}

}  // namespace

QString resolveFontFamily(const QString& requested) {
  if (requested.isEmpty()) {
    return requested;
  }

  // Text is measured on the JavaScript thread and painted on the GUI thread, so
  // the process-wide cache is shared between them. The lock covers only the
  // lookup and the insert: font files are loaded outside it, and QFontDatabase
  // synchronises its own state. Two threads asking for a new family at once
  // may both load it; the first result is kept.
  static std::mutex mutex;
  static QHash<QString, QString> resolved;
  {
    const std::lock_guard<std::mutex> lock(mutex);
    const auto found = resolved.constFind(requested);
    if (found != resolved.constEnd()) {
      return found.value();
    }
  }

  const QString family = loadFontFamily(requested);

  const std::lock_guard<std::mutex> lock(mutex);
  const auto found = resolved.constFind(requested);
  if (found != resolved.constEnd()) {
    return found.value();
  }
  resolved.insert(requested, family);
  return family;
}

QFont makeQFont(const TextFont& font) {
  QFont result;
  if (!font.family.isEmpty()) {
    result.setFamily(resolveFontFamily(font.family));
  }
  const FontSize size = fontSizeFor(font.pixelSize);
  if (const auto* pixels = std::get_if<PixelSize>(&size)) {
    result.setPixelSize(pixels->pixels);
  } else if (const auto* points = std::get_if<PointSize>(&size)) {
    result.setPointSizeF(points->points);
  }
  if (font.weight > 0) {
    // React Native's weights are the CSS 100..900 scale; QFont::Weight is the
    // same scale in Qt 6, so this is a direct mapping rather than a guess.
    result.setWeight(static_cast<QFont::Weight>(std::clamp(font.weight, 1, 1000)));
  }
  if (font.italic) {
    result.setItalic(true);
  }
  if (std::isfinite(font.letterSpacing) && font.letterSpacing != 0.0F) {
    result.setLetterSpacing(
        QFont::AbsoluteSpacing, static_cast<qreal>(font.letterSpacing));
  }
  if (font.underline) {
    result.setUnderline(true);
  }
  if (font.strikeOut) {
    result.setStrikeOut(true);
  }
  return result;
}

QString textFontCss(const TextFont& font) {
  QStringList parts;
  const FontSize size = fontSizeFor(font.pixelSize);
  if (const auto* pixels = std::get_if<PixelSize>(&size)) {
    parts << QStringLiteral("font-size:%1px").arg(pixels->pixels);
  } else if (const auto* points = std::get_if<PointSize>(&size)) {
    parts << QStringLiteral("font-size:%1pt")
                 .arg(QString::number(points->points, 'f', 1));
  }
  if (font.weight > 0) {
    parts << QStringLiteral("font-weight:%1").arg(std::clamp(font.weight, 1, 1000));
  }
  if (font.italic) {
    parts << QStringLiteral("font-style:italic");
  }
  if (!font.family.isEmpty()) {
    parts << QStringLiteral("font-family:%1")
                 .arg(cssString(resolveFontFamily(font.family)));
  }
  if (std::isfinite(font.letterSpacing) && font.letterSpacing != 0.0F) {
    parts << QStringLiteral("letter-spacing:%1px")
                 .arg(QString::number(static_cast<double>(font.letterSpacing), 'f', 4));
  }
  if (font.underline || font.strikeOut) {
    QStringList lines;
    if (font.underline) {
      lines << QStringLiteral("underline");
    }
    if (font.strikeOut) {
      lines << QStringLiteral("line-through");
    }
    parts << QStringLiteral("text-decoration:%1").arg(lines.join(QLatin1Char(' ')));
  }
  return parts.join(QLatin1Char(';'));
}

}  // namespace rnqnx::fabric
