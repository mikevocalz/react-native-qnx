# Run from this directory. The libfdt development headers and host library
# are external dependencies. The target BSP supplies its own libfdt objects.
OUT ?= ../../../build/rabbit-r1/startup
FDT_LIBS ?= -lfdt
WARN = -std=c11 -Wall -Wextra -Werror -O2
TARGET_CC ?= qcc
TARGET_FLAGS ?= -Vgcc_ntoaarch64le

.PHONY: all host test target-objects
all: host
host: $(OUT)/r1-check-span
$(OUT):
	mkdir -p "$@"
$(OUT)/r1-check-span: check_span.c memory.c board.h | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) check_span.c memory.c $(LDFLAGS) $(FDT_LIBS) -o "$@"
$(OUT)/marker-test: marker_test.c marker.c board.h | $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) marker_test.c marker.c $(LDFLAGS) -o "$@"
test: host $(OUT)/marker-test
	"$(OUT)/marker-test"
	python3 test_spans.py "$(OUT)/r1-check-span"
target-objects: $(addprefix $(OUT)/,marker.o timer.o memory.o)
# Rebuild for each invocation, as callers can switch compiler and sysroot.
.PHONY: force-target
$(OUT)/%.o: %.c board.h force-target | $(OUT)
	$(TARGET_CC) $(TARGET_FLAGS) $(CPPFLAGS) $(if $(FDT_INCLUDE),-I"$(FDT_INCLUDE)") $(WARN) -ffreestanding -c "$<" -o "$@"
