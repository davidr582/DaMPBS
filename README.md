# DaMPBS

A small multiprocessor (SMP) operating system for x86_64, written in C++.

## Build & run (WSL / Linux)

Requirements: `g++`, `make`, `nasm`, `qemu-system-x86`, `gdb`

```sh
make            # build .build/dampbs32.elf
make run        # QEMU with window, serial log in the terminal
make run-nox    # QEMU without window (quit with Ctrl-A X)
make debug      # QEMU waiting for GDB; then `make gdb` in a second terminal
make CPUS=8 run # number of emulated cores (default 4)
```

## Layout

| Folder    | Contents |
|-----------|----------|
| `boot/`   | multiboot header, 32-bit entry, switch to long mode, AP real-mode trampoline |
| `arch/x86/` | hardware access: CPU, I/O ports, serial, CGA, IDT, PIC, ACPI/MADT, LAPIC, IOAPIC, PS/2 |
| `drivers/` | device drivers built on top: keyboard (German layout) |
| `kernel/` | kernel core: entry, SMP startup, per-core data, interrupt dispatch, console, C++ runtime |
| `lib/`    | freestanding helpers: strings, output streams |

## Test keys

| Key | Effect |
|-----|--------|
| F9  | send a test IPI to all other cores (each reports in its window) |
| F10 | fatal page fault (register dump + panic) |
| F11 | breakpoint exception, execution continues |
| F12 | the core handling the keyboard interrupt reports in its window |
| Ctrl+Alt+Del | reboot |

## Roadmap

1. ~~Boot into 64-bit long mode, output on CGA + serial~~
2. ~~Interrupts: IDT, exceptions, LAPIC + IOAPIC (via ACPI MADT), keyboard~~
3. ~~Start application processors (INIT-SIPI-SIPI), per-core data~~ (up to 8 cores)
4. Spinlocks/ticket locks, prologue/epilogue model with big kernel lock, LAPIC timer
5. Threads: context switch, scheduler with global ready list, idle via IPI
6. Semaphores, sleeping, waiting rooms
