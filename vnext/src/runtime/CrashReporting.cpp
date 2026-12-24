#include "react-native-qnx/runtime/CrashReporting.h"

#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <signal.h>
#include <unistd.h>

namespace rnqnx::runtime {
namespace {

// Everything here is trivially destructible: a terminate or a signal can
// arrive while static objects are being destroyed.
static_assert(std::atomic<bool>::is_always_lock_free,
              "the signal handler relies on a lock-free flag");

constexpr std::size_t kMaxNotedMessage = 512;

/// The newest JavaScript error. A spin flag, not a mutex: the terminate
/// handler only tries it a bounded number of times, so a crash while another
/// thread holds it never deadlocks the report.
std::atomic_flag notedLock;  // Clear: C++20 value-initializes atomic_flag.
char notedMessage[kMaxNotedMessage + 1] = {};
std::size_t notedLength = 0;

/// Takes notedLock within a bounded number of attempts; false if it stays held.
bool tryLockNoted() noexcept {
  for (int attempt = 0; attempt < 1000; ++attempt) {
    if (!notedLock.test_and_set(std::memory_order_acquire)) return true;
  }
  return false;
}

constexpr int kFatalSignals[] = {SIGSEGV, SIGABRT, SIGBUS};
constexpr std::size_t kFatalSignalCount = sizeof(kFatalSignals) / sizeof(kFatalSignals[0]);
struct sigaction previousActions[kFatalSignalCount];
std::atomic<bool> reportingSignal{false};

std::terminate_handler previousTerminate = nullptr;
std::atomic<bool> reportingTerminate{false};

/// Async-signal-safe.
void writeAll(const char* data, std::size_t size) noexcept {
  while (size > 0) {
    const ssize_t written = ::write(STDERR_FILENO, data, size);
    if (written < 0) {
      if (errno == EINTR) continue;
      return;
    }
    data += written;
    size -= static_cast<std::size_t>(written);
  }
}

/// Async-signal-safe line building into a fixed buffer.
struct Line {
  char text[160];
  std::size_t length{0};

  void append(const char* part) noexcept {
    while (*part != '\0' && length + 1 < sizeof(text)) text[length++] = *part++;
  }
  void append(long value) noexcept {
    char digits[24];
    std::size_t count = 0;
    const bool negative = value < 0;
    unsigned long magnitude =
        negative ? 0UL - static_cast<unsigned long>(value) : static_cast<unsigned long>(value);
    do {
      digits[count++] = static_cast<char>('0' + magnitude % 10);
      magnitude /= 10;
    } while (magnitude != 0 && count < sizeof(digits));
    if (negative && length + 1 < sizeof(text)) text[length++] = '-';
    while (count > 0 && length + 1 < sizeof(text)) text[length++] = digits[--count];
  }
};

const char* signalName(int signo) noexcept {
  switch (signo) {
    case SIGSEGV: return "SIGSEGV";
    case SIGABRT: return "SIGABRT";
    case SIGBUS: return "SIGBUS";
    default: return "signal";
  }
}

void onFatalSignal(int signo, siginfo_t* /*info*/, void* /*context*/) {
  const int savedErrno = errno;
  // One line per process, even when several threads fault together.
  if (!reportingSignal.exchange(true)) {
    Line line;
    line.append("RNQNX_FATAL signal ");
    line.append(static_cast<long>(signo));
    line.append(" (");
    line.append(signalName(signo));
    line.append(") pid ");
    line.append(static_cast<long>(::getpid()));
    line.append("\n");
    writeAll(line.text, line.length);
  }
  // Give the signal back to whoever had it, then deliver it again. It stays
  // blocked until this handler returns, so a fault is re-raised by the
  // faulting instruction and an abort by the pending signal, both under the
  // restored disposition.
  for (std::size_t i = 0; i < kFatalSignalCount; ++i) {
    if (kFatalSignals[i] == signo) ::sigaction(signo, &previousActions[i], nullptr);
  }
  errno = savedErrno;
  ::raise(signo);
}

[[noreturn]] void onTerminate() noexcept {
  if (!reportingTerminate.exchange(true)) {
    try {
      const auto report = terminateReport(std::current_exception());
      std::fputs(report.c_str(), stderr);
      std::fflush(stderr);
    } catch (...) {
      static constexpr char kFallback[] = "RNQNX_FATAL terminate (the report could not be built)\n";
      writeAll(kFallback, sizeof(kFallback) - 1);
    }
  }
  if (previousTerminate != nullptr) previousTerminate();
  std::abort();
}

void install() noexcept {
  previousTerminate = std::set_terminate(onTerminate);
  struct sigaction action {};
  action.sa_sigaction = onFatalSignal;
  sigemptyset(&action.sa_mask);
  action.sa_flags = SA_SIGINFO;
  for (std::size_t i = 0; i < kFatalSignalCount; ++i) {
    ::sigaction(kFatalSignals[i], &action, &previousActions[i]);
  }
}

}  // namespace

bool crashReportingDisabled() noexcept {
  const char* value = std::getenv(kDisableCrashHandlerVariable);
  return value != nullptr && std::strcmp(value, "1") == 0;
}

bool installCrashReporting() noexcept {
  static const bool installed = [] {
    if (crashReportingDisabled()) return false;
    install();
    return true;
  }();
  return installed;
}

void noteJavaScriptError(std::string_view message) noexcept {
  // Bounded like the reader: a spinner at a higher fixed priority than the
  // holder (QNX schedules FIFO/RR by priority) must not spin forever. The
  // note is a crash hint, so dropping one under contention is acceptable.
  if (!tryLockNoted()) return;
  const std::size_t length = message.size() < kMaxNotedMessage ? message.size() : kMaxNotedMessage;
  for (std::size_t i = 0; i < length; ++i) {
    const auto c = static_cast<unsigned char>(message[i]);
    // One line on the console: no line breaks or terminal control bytes.
    notedMessage[i] = (c < 0x20 || c == 0x7f) ? ' ' : static_cast<char>(c);
  }
  notedMessage[length] = '\0';
  notedLength = length;
  notedLock.clear(std::memory_order_release);
}

std::string terminateReport(std::exception_ptr exception) {
  std::string report = "RNQNX_FATAL terminate: ";
  if (!exception) {
    report += "no active exception";
  } else {
    try {
      std::rethrow_exception(exception);
    } catch (const std::exception& error) {
      report += "uncaught exception: ";
      report += error.what();
    } catch (...) {
      report += "uncaught non-standard exception";
    }
  }
  // Copied into a stack buffer under the lock so nothing that can throw runs
  // while it is held. If the writer is the thread that is terminating, or
  // never lets go, the report goes out without the JavaScript error.
  char javaScriptError[kMaxNotedMessage + 1];
  std::size_t javaScriptErrorLength = 0;
  if (tryLockNoted()) {
    std::memcpy(javaScriptError, notedMessage, notedLength);
    javaScriptErrorLength = notedLength;
    notedLock.clear(std::memory_order_release);
  }
  if (javaScriptErrorLength != 0) {
    report += "; last JavaScript error: ";
    report.append(javaScriptError, javaScriptErrorLength);
  }
  report += '\n';
  return report;
}

}  // namespace rnqnx::runtime
