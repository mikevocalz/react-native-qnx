#include "board.h"

/* Read-only probe for AArch64 entry code once its exception level permits
 * access to the architectural virtual counter. GIC and timer IRQs stay idle. */
struct r1_timer_sample r1_sample_timer(void) {
  uint64_t frequency, counter;
  __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
  __asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(counter)::"memory");
  return (struct r1_timer_sample){(uint32_t)frequency, counter};
}
