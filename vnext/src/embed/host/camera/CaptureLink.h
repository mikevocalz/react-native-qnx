// SPDX-License-Identifier: MIT
#pragma once

namespace rnqnx::embedhost {

/// What a photo output needs to know about the session it is connected to.
/// The session owns it and changes it; its outputs only read it. An output
/// the session let go keeps its link, with `connected` false.
struct CaptureLink {
  /// False once the session was configured again without this output, or
  /// was disposed.
  bool connected{true};
  /// True between the session's start() and stop().
  bool running{false};
  /// The side the session's camera faces.
  bool front{false};
};

}  // namespace rnqnx::embedhost
