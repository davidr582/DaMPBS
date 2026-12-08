#include "arch/x86/ps2.h"
#include "arch/x86/cpu.h"
#include "arch/x86/io.h"

namespace {
	constexpr uint16_t DATA_PORT = 0x60;
	constexpr uint16_t STATUS_PORT = 0x64;   // read
	constexpr uint16_t COMMAND_PORT = 0x64;  // write

	enum Status : uint8_t {
		OUTPUT_FULL = 1 << 0,   // byte waiting for us
		INPUT_FULL = 1 << 1,    // controller has not consumed our last byte yet
		FROM_AUX = 1 << 5,      // waiting byte belongs to the mouse
	};

	enum Command : uint8_t {
		READ_CONFIG = 0x20,
		WRITE_CONFIG = 0x60,
		ENABLE_KEYBOARD_PORT = 0xAE,
		PULSE_RESET = 0xFE,
	};

	enum Config : uint8_t {
		KEYBOARD_INTERRUPT = 1 << 0,
		KEYBOARD_CLOCK_DISABLED = 1 << 4,
		TRANSLATION = 1 << 6,   // controller translates to scan code set 1
	};

	uint8_t status() { return IO::in8(STATUS_PORT); }

	void waitWritable() {
		while (status() & INPUT_FULL) {
			CPU::relax();
		}
	}

	void waitReadable() {
		while (!(status() & OUTPUT_FULL)) {
			CPU::relax();
		}
	}

	void command(Command cmd) {
		waitWritable();
		IO::out8(COMMAND_PORT, cmd);
	}

	void drain() {
		while (status() & OUTPUT_FULL) {
			IO::in8(DATA_PORT);
		}
	}
}  // namespace

void Ps2::init() {
	drain();
	command(READ_CONFIG);
	waitReadable();
	uint8_t config = IO::in8(DATA_PORT);

	config |= KEYBOARD_INTERRUPT | TRANSLATION;
	config &= ~KEYBOARD_CLOCK_DISABLED;
	command(WRITE_CONFIG);
	waitWritable();
	IO::out8(DATA_PORT, config);

	command(ENABLE_KEYBOARD_PORT);
	drain();
}

bool Ps2::readKeyboard(uint8_t& byte) {
	for (;;) {
		uint8_t state = status();
		if (!(state & OUTPUT_FULL)) {
			return false;
		}
		uint8_t data = IO::in8(DATA_PORT);
		if (!(state & FROM_AUX)) {
			byte = data;
			return true;
		}
	}
}

void Ps2::reboot() {
	CPU::disableInterrupts();
	command(PULSE_RESET);
	// Fallback: an empty IDT turns the next interrupt into a triple fault
	struct {
		uint16_t limit = 0;
		uint64_t base = 0;
	} __attribute__((packed)) empty_idt;
	asm volatile("lidt %0; int3" ::"m"(empty_idt));
	CPU::die();
}
