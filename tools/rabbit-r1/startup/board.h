#ifndef R1_BOARD_H
#define R1_BOARD_H

#include <stddef.h>
#include <stdint.h>

enum r1_span_result {
  R1_DT_CLEAR, /* Only relative to the supplied tree. */
  R1_OUTSIDE_BANK,
  R1_FIXED_RESERVATION,
  R1_UNPLACED_RESERVATION,
  R1_INVALID_TREE
};

enum r1_span_result r1_check_span(const void *fdt, size_t fdt_bytes,
                                  uint64_t start, uint64_t size);

struct r1_boot_contract {
  uint64_t ram_start, ram_bytes, uart_base;
};
/* Failure leaves out unchanged. Input is decimal or 0x-prefixed hex. */
int r1_parse_boot_contract(const char *text, struct r1_boot_contract *out);

/* Exact first-boot GIC/timer/UART description; this does not probe hardware. */
int r1_check_platform(const void *fdt, size_t fdt_bytes, uint64_t uart_base);

/* The BSP caller must have mapped and configured the UART, including normal
 * register bank selection, pins, baud rate, and clocks. poll_limit is per byte.
 */
size_t r1_write_marker(volatile uint32_t *uart, size_t mapped_bytes,
                       unsigned poll_limit);

struct r1_timer_sample {
  uint32_t frequency_hz;
  uint64_t ticks;
};

/* AArch64 only. Requires readable CNTFRQ_EL0 and CNTVCT_EL0. */
struct r1_timer_sample r1_sample_timer(void);

#endif
