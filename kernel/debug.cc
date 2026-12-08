#include "kernel/debug.h"
#include "arch/x86/cga.h"
#include "arch/x86/cpu.h"
#include "arch/x86/lapic.h"
#include "arch/x86/pit.h"
#include "arch/x86/serial.h"
#include "kernel/console.h"
#include "kernel/core.h"
#include "kernel/guard.h"
#include "kernel/sync/irqlock.h"
#include "lib/string.h"

namespace {
	SerialPort serial(SerialPort::COM1);
	IrqSpinlock serial_lock;
	CgaWindow console_window(0, 0, Cga::COLUMNS, Console::KOUT_ROWS, Cga::attribute(Cga::LIGHT_GREY), true);

	void writeSerial(const char* str, size_t length) {
		LockGuard<IrqSpinlock> hold(serial_lock);
		serial.write(str, length);
	}

	class ConsoleStream : public OutStream {
	protected:
		void emit(const char* str, size_t length) override {
			if (Core::online() > 1 && !Guard::active()) {
				panic("kout used without holding the guard");
			}
			console_window.write(str, length);
			writeSerial(str, length);
		}
	};

	// No locks at all: the other cores are halted when this is used
	class EmergencyStream : public OutStream {
	protected:
		void emit(const char* str, size_t length) override {
			console_window.write(str, length);
			serial.write(str, length);
		}
	};

	ConsoleStream console_stream;
	EmergencyStream emergency_stream;
	int halting_core = -1;   // core that reports a fatal error, -1 = none
}  // namespace

OutStream& kout = console_stream;
OutStream& kerr = emergency_stream;

OutStream& dout() { return Core::local().debug; }

void SerialLogStream::emit(const char* str, size_t length) { writeSerial(str, length); }

void Debug::init() {
	serial.init();
	console_window.clear();
}

// The other cores receive an NMI, which has no gate: they end up in unhandledException(),
// call this function too, find another core in charge and stop.
void Debug::haltOtherCores() {
	CPU::disableInterrupts();
	int me = static_cast<int>(Core::id());
	int expected = -1;
	if (!__atomic_compare_exchange_n(&halting_core, &expected, me, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
		if (expected == me) {
			return;  // already done by this core (e.g. exception report, then panic)
		}
		CPU::die();  // another core is reporting a fatal error
	}
	if (Core::online() > 1) {
		LApic::sendNmiToOthers();  // NMI: reaches them even with interrupts disabled
		Pit::delayMicroseconds(1000);
	}
	Cga::release();   // a full-screen app must not hide the error report
}

void panic(const char* message, const char* file, unsigned line) {
	Debug::haltOtherCores();

	CgaWindow panic_window(0, Cga::ROWS - 1, Cga::COLUMNS, 1, Cga::attribute(Cga::WHITE, Cga::RED));
	panic_window.clear();
	panic_window.write("PANIC: ", 7);
	panic_window.write(message, strlen(message));

	// straight to the port: the halted cores might have held the serial lock
	kerr.flush();
	const char* parts[] = {"\nPANIC: ", message};
	for (const char* part : parts) {
		serial.write(part, strlen(part));
	}
	if (file != nullptr) {
		serial.write(" (", 2);
		serial.write(file, strlen(file));
		char digits[12];
		unsigned count = 0;
		do {
			digits[count++] = static_cast<char>('0' + line % 10);
			line /= 10;
		} while (line != 0);
		serial.write(":", 1);
		while (count > 0) {
			serial.write(digits[--count]);
		}
		serial.write(")", 1);
	}
	serial.write("\n", 1);
	CPU::die();
}
