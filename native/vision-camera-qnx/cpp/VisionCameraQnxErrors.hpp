#pragma once

#include <exception>
#include <stdexcept>
#include <string>

namespace margelo::nitro::camera::qnx {

// Stable error codes for VisionCamera on QNX and Marathon. Each rejected
// Promise or thrown error carries one as the message prefix, `code: detail`;
// the app maps the prefix to its own failure states.
inline constexpr const char* kBackendUnavailable = "camera/backend-unavailable";
inline constexpr const char* kFrameProcessorsUnsupported = "camera/frame-processors-unsupported";
inline constexpr const char* kImageUnavailable = "camera/image-unavailable";

// No camera source is linked into this build yet. The libcamera source (N5)
// and the R1 source (N7) replace the methods that throw this.
inline std::runtime_error backendUnavailable(const std::string& operation) {
  return std::runtime_error(std::string(kBackendUnavailable) + ": " + operation +
                            " needs a camera source, and this build has none");
}

inline std::runtime_error frameProcessorsUnsupported(const std::string& operation) {
  return std::runtime_error(std::string(kFrameProcessorsUnsupported) + ": " + operation +
                            " is not available on QNX");
}

// react-native-nitro-image has no QNX backend yet (PR N12).
inline std::runtime_error imageUnavailable(const std::string& operation) {
  return std::runtime_error(std::string(kImageUnavailable) + ": " + operation +
                            " needs react-native-nitro-image, which has no QNX backend yet");
}

} // namespace margelo::nitro::camera::qnx
