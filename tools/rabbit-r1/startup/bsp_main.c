/* Experimental, single-core QNX board startup. No stock load address is assumed. */
#include <startup.h>
#include <aarch64/gic.h>
#include <libfdt.h>
#include <hw/8250.h>
#include "board.h"

/* -B start,size,uart is a hardware-qualified contract supplied by the owner.
 * The loader must pass a readable, complete live FDT in x0. Secondary CPUs
 * remain parked by firmware. UART clocks, pads and baud remain untouched.
 */
static uint64_t ram_start, ram_bytes, uart_base;

static void stop(const char *message) __attribute__((noreturn));
static void stop(const char *message) {
  kprintf("R1-QNX: refused: %s\n", message);
  for (;;) __asm__ volatile("wfe");
}

static void put_uart(int c) {
  chip_access(dbg_device[0].base, dbg_device[0].shift, 1, REG_MS);
  for (unsigned n = 0; n < 100000; ++n) {
    if (chip_read32(REG_LS) & LSR_TXRDY) {
      chip_write32(REG_TX, (unsigned)c);
      break;
    }
  }
  chip_done();
}

static void init_uart(unsigned channel, const char *options, const char *defaults) {
  (void)options;
  (void)defaults;
  dbg_device[channel].base = uart_base;
  dbg_device[channel].shift = 2;
  chip_access(uart_base, 2, 1, REG_MS);
  unsigned lcr = chip_read32(REG_LC);
  chip_done();
  /* DLAB/enhanced banks redirect TX writes to configuration registers. */
  if (lcr & LCR_DLAB) for (;;) __asm__ volatile("wfe");
}

/* The first slice never releases an application processor. */
unsigned board_smp_num_cpu(void) { return 1; }
void board_smp_init(struct smp_entry *entry, unsigned count) {
  (void)entry; (void)count;
  stop("unexpected SMP initialization");
}
int board_smp_start(unsigned cpu, void (*entry)(void)) {
  (void)cpu; (void)entry;
  return 0;
}
unsigned board_smp_adjust_num(unsigned cpu) { return cpu; }
/* add_ram() supplies the RAM asinfo node; no board-specific subregions yet. */
void init_asinfo(unsigned memory) { (void)memory; }

int main(int argc, char **argv) {
  int opt;
  while ((opt = getopt(argc, argv, "B:v")) != -1) {
    if (opt == 'B') {
      struct r1_boot_contract contract;
      if (ram_bytes || !r1_parse_boot_contract(optarg, &contract)) stop("invalid or duplicate -B contract");
      ram_start = contract.ram_start;
      ram_bytes = contract.ram_bytes;
      uart_base = contract.uart_base;
    }
    else if (opt == 'v') ++debug_flag;
    else stop("only -B and -v are supported");
  }
  if (optind != argc || !ram_bytes || !uart_base) stop("missing handoff contract");
  const struct debug_device debug[] = {{
    .name = "r1-inherited-uart", .init = init_uart, .put = put_uart,
    .callouts = {&display_char_8250_32b, &poll_key_8250_32b, &break_detect_8250_32b}
  }};
  select_debug(debug, sizeof(debug));
  kprintf("R1-QNX: startup entered\n");

  /* No FDT address inference or static 512 MiB fallback. A bad physical
   * pointer can still fault: readable x0 is part of the loader contract. */
  if (!boot_regs[0] || (boot_regs[0] & 7)) stop("missing/alignment of live FDT x0");
  const void *header = startup_memory_map(sizeof(struct fdt_header), boot_regs[0], PROT_READ);
  if (fdt_check_header(header)) stop("invalid FDT header");
  unsigned length = fdt_totalsize(header);
  startup_memory_unmap((void *)header);
  if (length < sizeof(struct fdt_header) || length > 2 * 1024 * 1024 || boot_regs[0] > UINT64_MAX - length)
    stop("FDT length out of bounds");
  fdt_init(boot_regs[0]);
  if (!fdt || r1_check_span(fdt, fdt_size, ram_start, ram_bytes) != R1_DT_CLEAR)
    stop("RAM conflicts with live FDT or reservations unresolved");
  if (!r1_check_platform(fdt, fdt_size, uart_base))
    stop("unsupported live GIC/timer/UART description");
  struct r1_timer_sample initial = r1_sample_timer();
  if (initial.frequency_hz != 13000000)
    stop("counter frequency differs from live/stock description");
  unsigned attempts;
  for (attempts = 0; attempts < 100000; ++attempts)
    if (r1_sample_timer().ticks != initial.ticks) break;
  if (attempts == 100000) stop("architectural counter did not advance");
  uint64_t image = (uint64_t)shdr->ram_paddr + shdr->addr_off;
  if (!shdr->ram_size || image < ram_start || image > ram_start + ram_bytes ||
      shdr->ram_size > ram_start + ram_bytes - image)
    stop("IFS destination outside qualified RAM");
  if (!(shdr->flags1 & STARTUP_HDR_FLAGS1_VIRTUAL)) stop("virtual image required");
  /* Only the qualified, reservation-free subrange enters the allocator.
   * Firmware allocations must already be represented in the supplied FDT. */
  avoid_ram(fdt_paddr, fdt_size);
  avoid_ram((uint64_t)shdr->image_paddr + shdr->addr_off, shdr->stored_size);
  add_ram(ram_start, ram_bytes);
  alloc_ram(image, shdr->ram_size, 1);
  fdt_asinfo();
  /* Match the SDK board sequence: disable hypervisor hosting and normalize
   * execution to EL1 before MMU/GIC/kernel initialization. */
  hypervisor_init(0);
  max_cpus = 1;
  init_smp();
  init_mmu();
  /* Stock MT6765 candidates, still subject to physical qualification. */
  gic_v3_set_paddr_range(0x0c000000, 0x0c100000, 0x200000, 0);
  gic_v3_initialize();
  init_qtime_v8gt(27, 28);
  init_cacheattr();
  init_cpuinfo();
  init_hwinfo();
  add_typed_string(_CS_MACHINE, "Rabbit R1 (experimental)");
  init_system_private();
  print_syspage();
  return 0;
}
