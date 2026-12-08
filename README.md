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
| `kernel/` | kernel core: entry, SMP startup, per-core data, interrupt dispatch, guard, console, C++ runtime |
| `kernel/sync/` | spin lock, ticket lock, interrupt-safe lock |
| `kernel/thread/` | threads, context switch, multiprocessor scheduler |
| `apps/`   | demo threads |
| `lib/`    | freestanding helpers: strings, output streams |

## Interrupt handling (prologue/epilogue model)

Every interrupt handler is a `Gate` with two halves:

- **prologue** – runs at once with interrupts disabled; prologues of different cores run in parallel.
- **epilogue** – runs afterwards with interrupts enabled, but under the `Guard` (a big kernel lock,
  implemented as a ticket lock): only one core at a time executes epilogues or guarded sections.
  If the core is already at epilogue level, the epilogue is queued in that core's queue.

Rules for output: `kout` (shared console) and a core's own window only at epilogue level
(`GuardedSection` in normal code); `dout()` (serial, per-core buffer) everywhere.

## Threads

Threads (`kernel/thread/`) are scheduled preemptively (10 ms time slices, LAPIC timer) from one
ready list shared by all cores, so they move between cores. The guard is held across every
context switch: no core can pick up a thread before its context has been saved. Each core has
an idle thread that sleeps with `hlt`; a core that makes a thread ready wakes a sleeping core
with an IPI. `Scheduler::kill()` ends threads on other cores via IPI as well.

The demo shows six counter threads; each line is drawn in the color of the core the thread
currently runs on.

## Test keys

| Key | Effect |
|-----|--------|
| F7  | kill thread A (wherever it runs), press again to restart it |
| F8  | race test: all cores increment shared counters (unprotected / atomic / spin lock / ticket lock) |
| F9  | send a test IPI to all other cores (each reports in its window) |
| F10 | fatal page fault (register dump + panic) |
| F11 | breakpoint exception, execution continues |
| F12 | the core handling the keyboard interrupt reports in its window |
| Ctrl+Alt+Del | reboot |

## Roadmap

1. ~~Boot into 64-bit long mode, output on CGA + serial~~
2. ~~Interrupts: IDT, exceptions, LAPIC + IOAPIC (via ACPI MADT), keyboard~~
3. ~~Start application processors (INIT-SIPI-SIPI), per-core data~~ (up to 8 cores)
4. ~~Spinlocks/ticket locks, prologue/epilogue model with big kernel lock, LAPIC timer~~
5. ~~Threads: context switch, scheduler with global ready list, idle via IPI~~
6. Semaphores, sleeping, waiting rooms
