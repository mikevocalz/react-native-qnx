#include "Verdict.h"
using namespace rnqnx::gpu;
static_assert(classify(false, true, false, 1, 3) == Verdict::WrongBackend);
static_assert(classify(true, false, false, 1, 3) == Verdict::MissingDevice);
static_assert(classify(true, true, true, 1, 3) == Verdict::Software);
static_assert(classify(true, true, false, 1, 0) == Verdict::OldApi);
static_assert(!passed(Verdict::Pending, true));
static_assert(!passed(Verdict::Ready, false));
static_assert(passed(classify(true, true, false, 1, 1), true));
static_assert(passed(classify(true, true, false, 2, 0), true));
int main() {}
