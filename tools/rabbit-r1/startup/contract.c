#include "board.h"

static int number(const char **cursor, uint64_t *value) {
  const char *p = *cursor;
  unsigned base = 10, count = 0;
  uint64_t result = 0;
  if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
  for (;; ++p) {
    unsigned digit;
    if (*p >= '0' && *p <= '9') digit = (unsigned)(*p - '0');
    else if (*p >= 'a' && *p <= 'f') digit = (unsigned)(*p - 'a' + 10);
    else if (*p >= 'A' && *p <= 'F') digit = (unsigned)(*p - 'A' + 10);
    else break;
    if (digit >= base || result > (UINT64_MAX - digit) / base) return 0;
    result = result * base + digit;
    ++count;
  }
  if (!count) return 0;
  *cursor = p;
  *value = result;
  return 1;
}

int r1_parse_boot_contract(const char *text, struct r1_boot_contract *out) {
  struct r1_boot_contract parsed;
  if (!text || !out || !number(&text, &parsed.ram_start) || *text++ != ',' ||
      !number(&text, &parsed.ram_bytes) || *text++ != ',' ||
      !number(&text, &parsed.uart_base) || *text != '\0') return 0;
  if (!parsed.ram_bytes || parsed.ram_start > UINT64_MAX - parsed.ram_bytes ||
      (parsed.ram_start & 4095) || (parsed.ram_bytes & 4095) ||
      (parsed.uart_base != 0x11002000 && parsed.uart_base != 0x11003000)) return 0;
  *out = parsed;
  return 1;
}
