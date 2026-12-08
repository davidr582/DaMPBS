#include "arch/x86/serial.h"
#include "arch/x86/io.h"
#include "arch/x86/cpu.h"

namespace {
	constexpr uint32_t UART_CLOCK = 115200;
	constexpr uint8_t LCR_DLAB = 1 << 7;
	constexpr uint8_t LCR_8N1 = 0x03;
	constexpr uint8_t LSR_TRANSMIT_EMPTY = 1 << 5;
}  // namespace

void SerialPort::set(Register reg, uint8_t value) { IO::out8(base + reg, value); }

uint8_t SerialPort::get(Register reg) { return IO::in8(base + reg); }

bool SerialPort::init(uint32_t baud) {
	// The scratch register tells us whether there is a UART at all
	set(SCRATCH, 0x5A);
	if (get(SCRATCH) != 0x5A) {
		present = false;
		return false;
	}

	uint16_t divisor = static_cast<uint16_t>(UART_CLOCK / baud);
	set(INTERRUPT_ENABLE, 0);
	set(LINE_CONTROL, LCR_DLAB);
	set(DIVISOR_LOW, divisor & 0xFF);
	set(DIVISOR_HIGH, divisor >> 8);
	set(LINE_CONTROL, LCR_8N1);
	set(FIFO_CONTROL, 0xC7);    // enable + clear FIFOs, 14 byte threshold
	set(MODEM_CONTROL, 0x03);   // DTR + RTS
	present = true;
	return true;
}

void SerialPort::write(char c) {
	if (!present) {
		return;
	}
	if (c == '\n') {
		write('\r');
	}
	while ((get(LINE_STATUS) & LSR_TRANSMIT_EMPTY) == 0) {
		CPU::relax();
	}
	set(DATA, static_cast<uint8_t>(c));
}

void SerialPort::write(const char* str, unsigned long length) {
	for (unsigned long i = 0; i < length; ++i) {
		write(str[i]);
	}
}
