// SPDX-License-Identifier: MIT
// libFuzzer target: SVG path data for react-native-svg <Path d> (native/qt/rnsvg).
// `d` is an app- or server-supplied string that reaches the parser unchecked.
// Besides memory and UB faults, the target checks that recording marker
// vertices never changes the parse.

#include "FuzzSupport.h"

#include "RnsvgPath.h"

#include <QPainterPath>
#include <QString>

#include <vector>

using namespace rnqnx::views::rnsvg;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  rnqnx::fuzz::silenceQtMessages();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const QString text = QString::fromUtf8(rnqnx::fuzz::bytesOf(data, size));

  bool plainOk = false;
  const QPainterPath plain = parseSvgPath(text, &plainOk);

  bool recordedOk = false;
  std::vector<PathVertex> vertices;
  const QPainterPath recorded = parseSvgPath(text, &recordedOk, &vertices);

  RNQNX_FUZZ_ASSERT(plainOk == recordedOk);
  RNQNX_FUZZ_ASSERT(plain.elementCount() == recorded.elementCount());
  if (!vertices.empty()) {
    RNQNX_FUZZ_ASSERT(vertices.front().subpathStart);
    RNQNX_FUZZ_ASSERT(vertices.back().subpathEnd);
  }
  return 0;
}
