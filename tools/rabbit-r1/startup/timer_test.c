#include "board.h"
#include <inttypes.h>
#include <stdio.h>
int main(void) {
  struct r1_timer_sample first = r1_sample_timer();
  for (unsigned i = 0; i < 100000; ++i) {
    struct r1_timer_sample next = r1_sample_timer();
    if (!first.frequency_hz || first.frequency_hz != next.frequency_hz ||
        next.ticks < first.ticks)
      return 1;
    if (next.ticks > first.ticks) {
      printf("counter advanced at %" PRIu32 " Hz\n", first.frequency_hz);
      return 0;
    }
  }
  return 1;
}
