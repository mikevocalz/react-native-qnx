/* Strict first-boot hardware description gate. Extend only with source evidence. */
#include "board.h"
#include <libfdt.h>
#include <string.h>

static int enabled(const void *tree, int node) {
  int bytes;
  const char *status = fdt_getprop(tree, node, "status", &bytes);
  return (!status && bytes == -FDT_ERR_NOTFOUND) ||
    (status && ((bytes == 5 && !memcmp(status, "okay", 5)) ||
                (bytes == 3 && !memcmp(status, "ok", 3))));
}

static int property(const void *tree, int node, const char *name,
                    const uint32_t *expected, unsigned count) {
  int bytes;
  const fdt32_t *value = fdt_getprop(tree, node, name, &bytes);
  if (!value || bytes != (int)(count * sizeof(*value))) return 0;
  for (unsigned i = 0; i < count; ++i)
    if (fdt32_to_cpu(value[i]) != expected[i]) return 0;
  return 1;
}

int r1_check_platform(const void *tree, size_t bytes, uint64_t uart_base) {
  if (!tree || fdt_check_full(tree, bytes)) return 0;
  int gic = fdt_node_offset_by_compatible(tree, -1, "arm,gic-v3");
  int timer = fdt_node_offset_by_compatible(tree, -1, "arm,armv8-timer");
  int uart = fdt_node_offset_by_compatible(tree, -1, "mediatek,mt6577-uart");
  const uint32_t gic_reg[] = {0, 0xc000000, 0, 0x40000,
                             0, 0xc100000, 0, 0x200000,
                             0, 0x10200a80, 0, 0x50};
  const uint32_t timer_irq[] = {1, 13, 8, 1, 14, 8, 1, 11, 8, 1, 10, 8};
  const uint32_t frequency[] = {13000000};
  if (gic < 0 || timer < 0 || !enabled(tree, gic) || !enabled(tree, timer) || fdt_parent_offset(tree, gic) != 0 ||
      fdt_parent_offset(tree, timer) != 0 ||
      fdt_node_offset_by_compatible(tree, gic, "arm,gic-v3") >= 0 ||
      fdt_node_offset_by_compatible(tree, timer, "arm,armv8-timer") >= 0 ||
      !property(tree, gic, "reg", gic_reg, 12) ||
      !property(tree, timer, "interrupts", timer_irq, 12) ||
      !property(tree, timer, "clock-frequency", frequency, 1)) return 0;
  for (; uart >= 0; uart = fdt_node_offset_by_compatible(tree, uart, "mediatek,mt6577-uart")) {
    const uint32_t uart_reg[] = {0, (uint32_t)uart_base, 0, 0x1000};
    if ((uart_base == 0x11002000 || uart_base == 0x11003000) &&
        fdt_parent_offset(tree, uart) == 0 && enabled(tree, uart) &&
        property(tree, uart, "reg", uart_reg, 4)) return 1;
  }
  return 0;
}
