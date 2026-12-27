#include "Verdict.h"
#include <string_view>
using namespace rnqnx::gpu;
static_assert(classify(false, true, false, 1, 3) == Verdict::WrongBackend);
static_assert(classify(true, false, false, 1, 3) == Verdict::MissingDevice);
static_assert(classify(true, true, true, 1, 3) == Verdict::Software);
static_assert(classify(true, true, false, 1, 0) == Verdict::OldApi);
static_assert(!passed(Verdict::Pending, true));
static_assert(!passed(Verdict::Ready, false));
static_assert(classify(true, true, false, 1, 1) == Verdict::OldApi);
static_assert(classify(true, true, false, 1, 2) == Verdict::OldApi);
static_assert(classify(true, true, false, 1, 3) == Verdict::OldApi);
static_assert(passed(classify(true, true, false, 1, 4), true));
static_assert(classify(true, true, true, 1, 4) == Verdict::Software);
static_assert(passed(classify(true, true, false, 2, 0), true));
static_assert(classify(true, true, false, 0, 99) == Verdict::OldApi);
static_assert(!supportsTarget(-1, -1));
static_assert(!supportsTarget(1, 3));
static_assert(supportsTarget(1, 4));
static_assert(supportsTarget(1, 5));
static_assert(supportsTarget(2, 0));
int main() {
  for (const Verdict rejected :
       {Verdict::Pending, Verdict::WrongBackend, Verdict::MissingDevice,
        Verdict::MissingQueue, Verdict::Software, Verdict::OldApi,
        Verdict::WrongPlatform, Verdict::SceneGraphError, Verdict::Timeout}) {
    if (passed(rejected, true) || passed(rejected, false) ||
        std::string_view(name(rejected)) == "unknown")
      return 1;
  }
  return 0;
}
