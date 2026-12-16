#include "LabelFit.h"

#include <QChar>
#include <QFont>
#include <QGlyphRun>
#include <QFontDatabase>
#include <QRawFont>
#include <QTextBoundaryFinder>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextOption>
#include <algorithm>
#include <stdexcept>

namespace rnqnx::identity {
namespace {

QFont launcherFont(const LauncherFace& face, qreal pixelSize, bool kerning) {
  QFont font(face.family);
  font.setWeight(QFont::Weight(face.weight));
  font.setPixelSize(qRound(pixelSize));
  font.setKerning(kerning);
  // Unhinted outlines give the same advances under CoreText and FreeType, so
  // a fit decision does not change with the machine running prepare-native.
  font.setHintingPreference(QFont::PreferNoHinting);
  return font;
}

struct SingleLine {
  qreal widthPx;
  int lineCount;
};

// QQuickText lays labels out with QTextLayout; use the same engine so shaping,
// kerning, bidi reordering and fallback match the launcher's text item.
SingleLine layOut(const QString& text, const QFont& font, bool wholePixelAdvances = false) {
  QTextLayout layout(text, font);
  QTextOption option;
  option.setWrapMode(QTextOption::NoWrap);
  // QQuickText enables design metrics for its default QtRendering type, so the
  // launcher lays out unrounded advances. Doing the same here also makes the
  // result independent of the FreeType versus CoreText engine on the host.
  option.setUseDesignMetrics(true);
  layout.setTextOption(option);
  layout.beginLayout();
  int lines = 0;
  qreal width = 0;
  for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
    line.setLineWidth(1.0e6);
    width = std::max(width, line.naturalTextWidth());
    ++lines;
  }
  layout.endLayout();
  if (wholePixelAdvances) {
    // Same shaping, bidi order and font fallback; only the advances change.
    qreal sum = 0;
    for (const auto& run : layout.glyphRuns()) {
      const auto raw = run.rawFont();
      for (const auto& advance : raw.advancesForGlyphIndexes(run.glyphIndexes(), QRawFont::UseDesignMetrics))
        sum += qRound(advance.x());
    }
    width = sum;
  }
  return {width, lines};
}

bool needsGlyph(char32_t codePoint) {
  const auto category = QChar::category(codePoint);
  return category != QChar::Separator_Space && category != QChar::Other_Format &&
      category != QChar::Mark_NonSpacing && category != QChar::Mark_Enclosing &&
      !(codePoint >= 0xFE00 && codePoint <= 0xFE0F);
}

} // namespace

QList<LauncherFace> registerFontFiles(const QStringList& files) {
  QList<LauncherFace> faces;
  for (const auto& file : files) {
    const int id = QFontDatabase::addApplicationFont(file);
    const auto names = id < 0 ? QStringList{} : QFontDatabase::applicationFontFamilies(id);
    const QRawFont raw(file, 20);
    // Weight comes from the file's OS/2 usWeightClass. QRawFont::weight() is
    // not usable here: Qt's FreeType engine (Linux, QNX) reports only regular
    // or bold, so Source Sans 3 Light read as 400 and both faces resolved to
    // Regular. CoreText (macOS) happened to report 300.
    const QByteArray os2 = raw.isValid() ? raw.fontTable("OS/2") : QByteArray();
    const QByteArray head = raw.isValid() ? raw.fontTable("head") : QByteArray();
    if (names.isEmpty() || os2.size() < 6 || head.isEmpty()) {
      throw std::runtime_error(("Cannot load launcher font " + file).toStdString());
    }
    const int weight = (quint8(os2[4]) << 8) | quint8(os2[5]);
    if (weight < 1 || weight > 1000) {
      throw std::runtime_error(("Launcher font " + file + " has no valid OS/2 weight").toStdString());
    }
    faces.append({names.first(), weight, head});
  }
  return faces;
}

LabelMeasurement measureLabel(const QString& text, const LabelBox& box) {
  if (text.isEmpty()) throw std::invalid_argument("Label text is empty.");
  if (box.faces.isEmpty()) throw std::invalid_argument("Label box has no font.");
  if (!(box.pixelSize > 0) || !(box.widthPx > 0)) {
    throw std::invalid_argument("Label box size and width must be positive.");
  }
  if (box.marginPx < 0 || box.marginPx >= box.widthPx) {
    throw std::invalid_argument("Label margin must be at least 0 and smaller than the box.");
  }
  LabelMeasurement result;
  result.boxWidthPx = box.widthPx;
  result.marginPx = box.marginPx;
  result.mightBeRichText = Qt::mightBeRichText(text);
  result.rightToLeft = text.isRightToLeft();
  QList<QFont> fonts;
  for (const auto& face : box.faces) {
    const auto font = launcherFont(face, box.pixelSize, !box.wholePixelAdvances);
    if (!face.headTable.isEmpty() && QRawFont::fromFont(font).fontTable("head") != face.headTable) {
      throw std::runtime_error(("Qt resolved launcher face " + face.name() +
          " to a different font file; the measurement would not use that face.").toStdString());
    }
    fonts.append(font);
    const auto line = layOut(text, font, box.wholePixelAdvances);
    result.lineCount = std::max(result.lineCount, line.lineCount);
    if (line.widthPx > result.widthPx || result.widestFace.isEmpty()) {
      result.widthPx = std::max(result.widthPx, line.widthPx);
      result.widestFace = face.name();
    }
  }
  for (const char32_t codePoint : text.toUcs4()) {
    if (!needsGlyph(codePoint) || result.fallbackCodePoints.contains(codePoint)) continue;
    for (const auto& font : fonts) {
      if (!QRawFont::fromFont(font).supportsCharacter(codePoint)) {
        result.fallbackCodePoints.append(codePoint);
        break;
      }
    }
  }
  if (!result.fits()) {
    QTextBoundaryFinder words(QTextBoundaryFinder::Word, text);
    for (auto end = words.toNextBoundary(); end > 0; end = words.toNextBoundary()) {
      if (!(words.boundaryReasons() & QTextBoundaryFinder::EndOfItem)) continue;
      const auto prefix = text.left(end).trimmed();
      if (prefix.isEmpty() || prefix == text) continue;
      // Never offer a markup fragment such as "<b>Notes" as a label.
      if (prefix.contains(QLatin1Char('<')) || prefix.contains(QLatin1Char('&'))) continue;
      qreal width = 0;
      for (const auto& font : fonts) width = std::max(width, layOut(prefix, font, box.wholePixelAdvances).widthPx);
      if (width > result.limitPx()) break;
      result.suggestion = prefix;
    }
  }
  return result;
}

} // namespace rnqnx::identity
