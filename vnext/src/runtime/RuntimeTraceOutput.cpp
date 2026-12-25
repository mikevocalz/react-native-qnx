// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/RuntimeTraceOutput.h"

#if RNQNX_ENABLE_FRAME_TRACE
#include <cerrno>
#include <cstring>
#include <sstream>
#include <stdexcept>

#include <fcntl.h>
#include <unistd.h>

namespace rnqnx::runtime {
namespace {
[[noreturn]] void fail(const char* step, int error) {
  throw std::runtime_error(std::string("trace export ") + step + " failed: " + std::strerror(error));
}
}  // namespace

void writeTrace(const TraceSnapshot& snapshot, TraceFileFormat format, std::ostream& output) {
  switch (format) {
    case TraceFileFormat::Chrome: RuntimeTrace::writeChromeTrace(snapshot, output); return;
    case TraceFileFormat::Native: RuntimeTrace::writeJson(snapshot, output); return;
  }
  throw std::runtime_error("trace export format unknown");
}

void exportTraceFile(const TraceSnapshot& snapshot, TraceFileFormat format, const std::string& path) {
  // Encode first: a serialization failure leaves nothing on disk.
  std::ostringstream encoded;
  writeTrace(snapshot, format, encoded);
  const auto bytes = encoded.str();
  // POSIX open(2): O_EXCL with O_CREAT fails on any existing path, a symbolic
  // link included, so an export never overwrites or redirects through one.
  // https://pubs.opengroup.org/onlinepubs/9799919799/functions/open.html
  const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  if (fd < 0) fail("open", errno);
  const auto abandon = [&](const char* step, int error) {
    ::close(fd);
    ::unlink(path.c_str());  // This call created it, so it is ours to remove.
    fail(step, error);
  };
  std::size_t written = 0;
  while (written < bytes.size()) {
    const auto n = ::write(fd, bytes.data() + written, bytes.size() - written);
    if (n < 0 && errno == EINTR) continue;
    if (n <= 0) abandon("write", n < 0 ? errno : EIO);
    written += static_cast<std::size_t>(n);
  }
  if (::close(fd) != 0) {
    const int error = errno;
    ::unlink(path.c_str());
    fail("close", error);
  }
}

}  // namespace rnqnx::runtime
#endif
