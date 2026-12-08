#include "kernel/debug.h"
#include "arch/x86/cga.h"
#include "arch/x86/cpu.h"
#include "arch/x86/serial.h"
#include "kernel/console.h"
#include "lib/string.h"

namespace {
	SerialPort serial(SerialPort::COM1);
	CgaWindow console_window(0, 0, Cga::COLUMNS, Console::MAIN_ROWS, Cga::attribute(Cga::LIGHT_GREY), true);

	class SerialStream : public OutStream {
	protected:
		void emit(const char* str, size_t length) override { serial.write(str, length); }
	};

	class ConsoleStream : public OutStream {
	protected:
		void emit(const char* str, size_t length) override {
			console_window.write(str, length);
			serial.write(str, length);
		}
	};

	SerialStream serial_stream;
	ConsoleStream console_stream;
}  // namespace

OutStream& kout = console_stream;
OutStream& dout = serial_stream;

void Debug::init() {
	serial.init();
	console_window.clear();
}

void panic(const char* message, const char* file, unsigned line) {
	CPU::disableInterrupts();
	CgaWindow panic_window(0, Cga::ROWS - 1, Cga::COLUMNS, 1, Cga::attribute(Cga::WHITE, Cga::RED));
	panic_window.clear();

	panic_window.write("PANIC: ", 7);
	panic_window.write(message, strlen(message));

	dout << endl << "PANIC: " << message;
	if (file != nullptr) {
		dout << " (" << file << ':' << dec << line << ')';
	}
	dout << endl;
	CPU::die();
}
