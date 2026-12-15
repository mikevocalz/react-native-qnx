#include "board.h"

size_t r1_write_marker(volatile uint32_t *uart, size_t mapped_bytes,
                       unsigned poll_limit) {
  static const char marker[] = "R1-QNX: startup entered\r\n";
  /* MediaTek's 8250 uses 32-bit MMIO with a register stride of four bytes.
   * LSR is register 5. THRE (bit 5) permits the next transmit write. */
  if (!uart || (uintptr_t)uart % sizeof(*uart) ||
      mapped_bytes < 6 * sizeof(*uart))
    return 0;
  for (size_t i = 0; i < sizeof(marker) - 1; ++i) {
    unsigned remaining = poll_limit;
    while (remaining && !(uart[5] & 0x20u))
      --remaining;
    if (!remaining)
      return i;
    uart[0] = (unsigned char)marker[i];
  }
  return sizeof(marker) - 1;
}
