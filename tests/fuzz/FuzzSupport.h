// SPDX-License-Identifier: MIT
#pragma once

// Shared by the libFuzzer targets in tests/fuzz. Built only with
// RNQNX_BUILD_FUZZERS=ON (cmake/RnqnxFuzzers.cmake); never part of a product.

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace rnqnx::fuzz {

// Qt reports rejected input (an invalid QPainterPath point, a bad JSON value)
// through qWarning. Printing that for every input slows the fuzzer and buries
// the sanitizer report, so the targets drop it. A real fault still aborts.
inline void silenceQtMessages() {
  qInstallMessageHandler([](QtMsgType type, const QMessageLogContext&, const QString& message) {
    if (type == QtFatalMsg) {
      std::fprintf(stderr, "qFatal: %s\n", qPrintable(message));
      std::abort();
    }
  });
}

// The input as a QByteArray without a copy. Valid only during the call.
inline QByteArray bytesOf(const std::uint8_t* data, std::size_t size) {
  return QByteArray::fromRawData(reinterpret_cast<const char*>(data), static_cast<qsizetype>(size));
}

// A property the code under test documents. A failure is a finding, reported
// like a sanitizer error so libFuzzer saves the input.
[[noreturn]] inline void propertyFailed(const char* expression, const char* file, int line) {
  std::fprintf(stderr, "FUZZ PROPERTY FAILED: %s at %s:%d\n", expression, file, line);
  std::abort();
}

}  // namespace rnqnx::fuzz

#define RNQNX_FUZZ_ASSERT(expression) \
  ((expression) ? static_cast<void>(0) : ::rnqnx::fuzz::propertyFailed(#expression, __FILE__, __LINE__))
