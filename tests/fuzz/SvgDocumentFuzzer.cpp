// SPDX-License-Identifier: MIT
// libFuzzer target: the allow-list validator that stands between an SVG
// document from JavaScript or the network and Qt SVG (native/qt/svg). The
// validator is the security boundary for <QtSvg source>, so it must reject
// or accept every byte sequence without a fault, and what it accepts must be
// within its own documented limits.

#include "FuzzSupport.h"

#include "SvgDocument.h"
#include "SvgDocumentValidation.h"
#include "SvgPathValidation.h"
#include "SvgTransformValidation.h"

#include <QString>

using namespace rnqnx::views;
using namespace rnqnx::views::detail;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  rnqnx::fuzz::silenceQtMessages();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const QByteArray bytes = rnqnx::fuzz::bytesOf(data, size);

  // The whole document, as QtSvgItem::setSource passes it.
  if (!validateSvgDocument(bytes)) {
    RNQNX_FUZZ_ASSERT(bytes.size() <= kSvgMaxDocumentBytes);
  }

  // The attribute grammars on their own: the document path reaches them only
  // after a well-formed element, so a direct call covers far more of them.
  const QString text = QString::fromUtf8(bytes);
  (void)isSupportedSvgPath(text);
  if (const auto transform = parseSvgTransform(text)) {
    // parseSvgTransform promises a bounded result (it checks every product).
    RNQNX_FUZZ_ASSERT(isBoundedSvgTransform(*transform));
  }
  return 0;
}
