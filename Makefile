# DaMPBS – build system
# `make`         build the kernel
# `make run`     boot in QEMU (window if a display is available, serial log in terminal)
# `make run-nox` boot in QEMU without window (serial only, quit with Ctrl-A X)
# `make debug`   boot in QEMU halted, waiting for GDB on :1234
# `make gdb`     attach GDB to a running `make debug`

BUILD   := .build
KERNEL  := $(BUILD)/dampbs.elf
IMAGE   := $(BUILD)/dampbs32.elf
CPUS    ?= 4
MEM     ?= 512M

CXX     := g++
AS      := nasm
LD      := ld
OBJCOPY := objcopy

CXX_SRC := $(shell find kernel arch drivers apps lib -name '*.cc')
ASM_SRC := $(shell find boot arch -name '*.asm')
OBJS    := $(patsubst %,$(BUILD)/%.o,$(ASM_SRC) $(CXX_SRC))
DEPS    := $(OBJS:.o=.d)

CXXFLAGS := -std=c++20 -O2 -g -Wall -Wextra -Werror=return-type -I. \
            -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -fno-use-cxa-atexit -fno-stack-protector -fno-pic -fno-pie \
            -fno-omit-frame-pointer -mno-red-zone -mgeneral-regs-only \
            -nostdlib -MMD -MP
ASFLAGS  := -f elf64 -g -F dwarf -I./
LDFLAGS  := -nostdlib -static -z max-page-size=0x1000 -T linker.ld

.PHONY: all run run-nox debug gdb clean

all: $(IMAGE)

$(BUILD)/%.cc.o: %.cc
	@mkdir -p $(@D)
	@echo "CXX  $<"
	@$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.asm.o: %.asm
	@mkdir -p $(@D)
	@echo "ASM  $<"
	@$(AS) $(ASFLAGS) -MD $(@:.o=.d) -MP $< -o $@

$(KERNEL): $(OBJS) linker.ld
	@echo "LD   $@"
	@$(LD) $(LDFLAGS) -o $@ $(OBJS)

# QEMU's multiboot loader only accepts 32-bit ELF files
$(IMAGE): $(KERNEL)
	@$(OBJCOPY) -I elf64-x86-64 -O elf32-i386 $< $@

QEMU      := qemu-system-x86_64
QEMUFLAGS := -kernel $(IMAGE) -smp $(CPUS) -m $(MEM) -no-reboot -d guest_errors

run: all
	$(QEMU) $(QEMUFLAGS) -serial stdio

run-nox: all
	$(QEMU) $(QEMUFLAGS) -nographic

debug: all
	$(QEMU) $(QEMUFLAGS) -serial stdio -s -S

gdb:
	gdb -q $(KERNEL) -ex 'target remote :1234'

clean:
	rm -rf $(BUILD)

-include $(DEPS)
