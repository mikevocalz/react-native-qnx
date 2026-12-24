// SPDX-License-Identifier: MIT
// libFuzzer target: the BlurHash and ThumbHash placeholder decoders
// (vnext/src/views/qt/image). Hashes arrive from app code, from
// `blurhash:/` and `thumbhash:/` URIs and from server JSON, so every byte
// sequence must decode to an image or to a null image without a fault.
//
// Input layout: byte 0 and byte 1 pick the BlurHash output size (1..8 px;
// the callers clamp to 128, but the size only scales the pixel loop the hash
// bytes never reach, and a small one keeps the target fast); the rest is the
// hash text.

#include "FuzzSupport.h"

#include "react-native-qnx/views/image/BlurHash.h"
#include "react-native-qnx/views/image/ThumbHash.h"

#include <QImage>
#include <QString>

using namespace rnqnx::views;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  rnqnx::fuzz::silenceQtMessages();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  if (size < 2) return 0;
  const int width = 1 + data[0] % 8;
  const int height = 1 + data[1] % 8;
  const QByteArray hash = rnqnx::fuzz::bytesOf(data + 2, size - 2);

  const QImage blur = decodeBlurHash(QString::fromLatin1(hash), width, height);
  if (!blur.isNull()) RNQNX_FUZZ_ASSERT(blur.width() == width && blur.height() == height);

  // Raw bytes, as ImageHashVectorsTest feeds them, and base64 text, as the
  // `thumbhash:/` URI and the `thumbhash` source key carry them.
  for (const QImage& thumb : {decodeThumbHash(hash), decodeThumbHash(QString::fromLatin1(hash))}) {
    if (thumb.isNull()) continue;
    // About 32 px on the long side (ThumbHash.h), never empty.
    RNQNX_FUZZ_ASSERT(thumb.width() >= 1 && thumb.width() <= 32);
    RNQNX_FUZZ_ASSERT(thumb.height() >= 1 && thumb.height() <= 32);
  }
  return 0;
}
