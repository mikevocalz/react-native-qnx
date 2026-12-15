#include "board.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  uint32_t registers[6] = {0};
  registers[0] = 0x99;
  assert(r1_write_marker(NULL, sizeof(registers), 1) == 0);
  assert(r1_write_marker(registers, sizeof(registers) - 1, 1) == 0);
  assert(r1_write_marker(registers, sizeof(registers), 5) == 0);
  registers[5] = 0x20;
  assert(r1_write_marker(registers, sizeof(registers), 0) == 0);
  assert(registers[0] == 0x99);
  assert(r1_write_marker(registers, sizeof(registers), 1) ==
         sizeof("R1-QNX: startup entered\r\n") - 1);
  assert(registers[0] == '\n');
  puts("UART marker: bounds, timeout and ready register fixture passed");
  return 0;
}
