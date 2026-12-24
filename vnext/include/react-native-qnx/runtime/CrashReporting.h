#pragma once

#include <exception>
#include <string>
#include <string_view>

namespace rnqnx::runtime {

/// Set to `1` to skip `installCrashReporting`.
inline constexpr const char* kDisableCrashHandlerVariable = "RNQNX_DISABLE_CRASH_HANDLER";

/// Installs process-wide crash diagnostics, once. Every `QtReactHost`
/// constructor calls it; an app entry point may call it earlier.
///
/// - A `std::terminate` handler writes one `RNQNX_FATAL terminate: ...` line to
///   stderr naming the active exception (or that there was none) and the last
///   JavaScript error the host recorded, then hands over to the handler that
///   was installed before it (normally the C++ runtime's, which aborts).
/// - `SIGSEGV`, `SIGABRT` and `SIGBUS` handlers write one
///   `RNQNX_FATAL signal <n> (<name>) pid <pid>` line with `write(2)` only, put
///   back the disposition the signal had before (the default action, or a
///   sanitizer's handler) and raise the signal again. The process still ends
///   the way it would have: QNX's dumper and core files see the same signal.
///
/// Nothing else changes: no alternate signal stack is installed, so a stack
/// overflow may end the process before the marker line is written, and the
/// core file is still produced. Returns false when `RNQNX_DISABLE_CRASH_HANDLER`
/// is `1` (nothing is installed), true otherwise.
bool installCrashReporting() noexcept;

/// Whether `RNQNX_DISABLE_CRASH_HANDLER` is set to `1`.
bool crashReportingDisabled() noexcept;

/// Remembers the newest JavaScript error message, cut to one line of at most
/// 512 bytes with control bytes blanked, for the terminate report. Any thread.
/// A note that loses a race with another writer or the reader is dropped.
void noteJavaScriptError(std::string_view message) noexcept;

/// The line the terminate handler writes for `exception`, which may be null.
std::string terminateReport(std::exception_ptr exception);

}  // namespace rnqnx::runtime
