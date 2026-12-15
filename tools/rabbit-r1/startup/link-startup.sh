#!/usr/bin/env bash
# Produces a fully resolved ET_REL bootstrap for mkifs relocation.
# Runs inside the licensed SDK environment. BSP public headers stay external.
set -euo pipefail
: "${R1_STARTUP_HEADERS:?Set R1_STARTUP_HEADERS to the extracted BSP startup/lib/public directory}"
: "${QNX_HOST:?Source the SDP environment}"
: "${QNX_TARGET:?Source the SDP environment}"
[[ -f "$R1_STARTUP_HEADERS/startup.h" ]] || { echo 'Missing BSP startup.h' >&2; exit 1; }
mkdir -p objects
cc="$QNX_HOST/usr/bin/qcc"
"$cc" -Vgcc_ntoaarch64le -O2 -Wall -Wextra -Werror -mgeneral-regs-only -mstrict-align \
  -fno-store-merging -fno-gcse -fno-inline-small-functions -fno-PIE \
  -I"$R1_STARTUP_HEADERS" -c bsp_main.c -o objects/bsp_main.o
"$cc" -Vgcc_ntoaarch64le -nostartup -static -Wl,-r -Wl,-u_start -Wl,--undefined=__ssp_fail \
  -Wl,-Map,objects/startup-rabbit-r1.map -o objects/startup-rabbit-r1 \
  objects/bsp_main.o objects/memory.o objects/platform.o objects/contract.o objects/timer.o -Wl,--start-group -lstartup -lfdt -llzo2 -lucl -ldrvr -Wl,--end-group
readelf -h objects/startup-rabbit-r1 > objects/startup-rabbit-r1.header
for field in 'Class:.*ELF64' 'Data:.*little endian' 'Type:.*REL ' 'Machine:.*AArch64'; do
  grep -Eq "$field" objects/startup-rabbit-r1.header
done
readelf -l objects/startup-rabbit-r1 > objects/startup-rabbit-r1.segments
if grep -Eq 'INTERP|DYNAMIC' objects/startup-rabbit-r1.segments; then
  echo 'Startup must be static without an interpreter.' >&2; exit 1
fi
if nm -u objects/startup-rabbit-r1 | grep -q .; then
  echo 'Startup has unresolved symbols.' >&2; exit 1
fi
cat objects/startup-rabbit-r1.header
