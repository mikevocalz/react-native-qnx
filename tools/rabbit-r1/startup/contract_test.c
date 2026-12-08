#include "board.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
  struct r1_boot_contract parsed = {0};
  assert(r1_parse_boot_contract("0x40000000,0x1000000,0x11002000", &parsed));
  assert(parsed.ram_start == 0x40000000 && parsed.ram_bytes == 0x1000000 && parsed.uart_base == 0x11002000);
  assert(r1_parse_boot_contract("1073741824,16777216,285224960", &parsed));
  assert(parsed.uart_base == 0x11003000);
  const char *bad[] = {"", "1", "0,4096", "0,4096,0x11002000,1", "0,0,0x11002000",
    "1,4096,0x11002000", "0,4095,0x11002000", "-4096,4096,0x11002000",
    "+0,4096,0x11002000", " 0,4096,0x11002000", "0,4096,0xdeadbeef",
    "18446744073709551616,4096,0x11002000", "0,18446744073709551616,0x11002000",
    "0xfffffffffffff000,4096,0x11002000", "0x,4096,0x11002000", "0,4096,0x11002000x"};
  for (unsigned i = 0; i < sizeof(bad)/sizeof(*bad); ++i) {
    struct r1_boot_contract before = parsed;
    assert(!r1_parse_boot_contract(bad[i], &parsed));
    assert(parsed.ram_start == before.ram_start && parsed.ram_bytes == before.ram_bytes && parsed.uart_base == before.uart_base);
  }
  assert(!r1_parse_boot_contract(NULL, &parsed));
  assert(!r1_parse_boot_contract("0,4096,0x11002000", NULL));
  puts("20 boot-contract cases passed");
}
