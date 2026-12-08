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
| `boot/`   | multiboot header, 32-bit entry, switch to long mode |
| `arch/x86/` | hardware access: I/O ports, CPU, serial port, CGA text mode |
| `kernel/` | kernel core: entry, debug output, C++ runtime support |
| `lib/`    | freestanding helpers: strings, output streams |

## Roadmap

1. ~~Boot into 64-bit long mode, output on CGA + serial~~
2. Interrupts: IDT, exceptions, LAPIC + IOAPIC (via ACPI MADT), keyboard
3. Start application processors (INIT-SIPI-SIPI), per-core data
4. Spinlocks/ticket locks, prologue/epilogue model with big kernel lock, LAPIC timer
5. Threads: context switch, scheduler with global ready list, idle via IPI
6. Semaphores, sleeping, waiting rooms
