// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/runtime/RuntimeTrace.h"

#if RNQNX_ENABLE_FRAME_TRACE
#include <cstdint>
#include <iosfwd>
#include <string>

namespace rnqnx::runtime {

/// How a frozen session is written. Both go to any std::ostream, so an
/// embedder can send a trace to a file, a socket or memory.
enum class TraceFileFormat : std::uint8_t {
  /// RuntimeTrace::writeJson: this project's schema 2.
  Native,
  /// RuntimeTrace::writeChromeTrace: Chrome Trace Event Format, for Perfetto
  /// (https://ui.perfetto.dev) and chrome://tracing.
  Chrome,
};

/// Serializes `snapshot` in `format`. Throws std::runtime_error when the
/// stream fails. Call after freeze(), outside recorder callbacks.
void writeTrace(const TraceSnapshot& snapshot, TraceFileFormat format, std::ostream& output);

/// Creates `path` as a new owner-only (0600) file and writes `snapshot` to it.
/// Never replaces or follows an existing path (O_CREAT | O_EXCL); a partly
/// written file is removed. Throws std::runtime_error naming the failed step.
void exportTraceFile(const TraceSnapshot& snapshot, TraceFileFormat format, const std::string& path);

}  // namespace rnqnx::runtime
#endif
