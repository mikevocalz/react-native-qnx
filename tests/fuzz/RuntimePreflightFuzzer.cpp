// SPDX-License-Identifier: MIT
// libFuzzer target: the native runner preflight (vnext/src/runtime/
// RuntimePreflight.cpp). It reads rnqnx-app.json, which ships inside the app
// bundle, and the bundle's Hermes bytecode header before any JavaScript
// runs, so a malformed app must produce a result, never a fault.
//
// Input layout, NUL-separated: <rnqnx-runtime.json> \0 <rnqnx-app.json> \0
// <bundle prefix>. An empty runtime part means the file is absent; no first
// NUL means the app file is absent.

#include "FuzzSupport.h"

#include "react-native-qnx/runtime/RuntimePreflight.h"

#include <optional>
#include <variant>

using namespace rnqnx::runtime;

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  rnqnx::fuzz::silenceQtMessages();
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
  const QByteArray input = rnqnx::fuzz::bytesOf(data, size);
  const qsizetype first = input.indexOf('\0');
  std::optional<QByteArray> runtimeJson;
  std::optional<QByteArray> appJson;
  QByteArray bundle;
  const QByteArray runtimePart = first < 0 ? input : input.left(first);
  if (!runtimePart.isEmpty()) runtimeJson = runtimePart;
  if (first >= 0) {
    const qsizetype second = input.indexOf('\0', first + 1);
    appJson = second < 0 ? input.mid(first + 1) : input.mid(first + 1, second - first - 1);
    if (second >= 0) bundle = input.mid(second + 1);
  }

  const auto bytecode = hermesBytecodeVersion(bundle);
  if (bytecode) RNQNX_FUZZ_ASSERT(bundle.size() >= 12);

  const PreflightResult result = checkRuntimePreflight(runtimeJson, appJson, bytecode);
  // Contract (RuntimePreflight.h): no app file is NotChecked and nothing else;
  // an app file without a runner file is Invalid, never Compatible.
  RNQNX_FUZZ_ASSERT(std::holds_alternative<PreflightNotChecked>(result) == !appJson.has_value());
  if (appJson && !runtimeJson) RNQNX_FUZZ_ASSERT(std::holds_alternative<PreflightInvalid>(result));
  if (const auto* incompatible = std::get_if<PreflightIncompatible>(&result)) {
    RNQNX_FUZZ_ASSERT(!incompatible->rows.empty());
  }
  if (const auto* invalid = std::get_if<PreflightInvalid>(&result)) {
    RNQNX_FUZZ_ASSERT(!invalid->reason.isEmpty());
  }

  // The screen text is built from attacker-chosen package names and versions.
  const QString title = preflightTitle(result);
  const QString message = preflightMessage(result);
  RNQNX_FUZZ_ASSERT(!title.isEmpty());
  const bool shown = std::holds_alternative<PreflightIncompatible>(result) ||
                     std::holds_alternative<PreflightInvalid>(result);
  RNQNX_FUZZ_ASSERT(message.isEmpty() != shown);
  return 0;
}
