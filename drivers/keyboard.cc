#include "drivers/keyboard.h"
#include "arch/x86/ioapic.h"
#include "arch/x86/lapic.h"
#include "arch/x86/ps2.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/vectors.h"

namespace {
	constexpr unsigned ISA_IRQ_KEYBOARD = 1;
}  // namespace

Keyboard keyboard;

void Keyboard::init() {
	Ps2::init();
	Interrupts::assign(Vector::KEYBOARD, *this);
	IOApic::routeIsa(ISA_IRQ_KEYBOARD, Vector::KEYBOARD);
	IOApic::allowIsa(ISA_IRQ_KEYBOARD);

	// The interrupt is edge triggered: a byte that arrived while the input was still
	// masked keeps the line high forever. Reading it lowers the line again.
	uint8_t stale;
	while (Ps2::readKeyboard(stale)) {
	}
}

void Keyboard::handle(InterruptFrame&) {
	uint8_t byte;
	Key key;
	while (Ps2::readKeyboard(byte)) {
		if (decoder.feed(byte, key)) {
			onKey(key);
		}
	}
}

// For now: echo on the console (a proper input buffer follows with threads)
void Keyboard::onKey(const Key& key) {
	if (key.special == Key::DELETE && key.has(Key::CTRL) && key.has(Key::ALT)) {
		kout << endl << "rebooting..." << endl;
		Ps2::reboot();
	}
	if (key.special == Key::F9) {
		Core::out() << "ping others" << endl;
		LApic::sendIpiToOthers(Vector::PING);
		return;
	}
	if (key.special == Key::F10) {
		// beyond the identity mapped 4 GiB: fatal page fault
		*reinterpret_cast<volatile uint64_t*>(0x123400000000) = 42;
	}
	if (key.special == Key::F11) {
		asm volatile("int3");  // exercise the exception path
		return;
	}
	if (key.special == Key::F12) {
		Core::out() << "keyboard IRQ" << endl;
		return;
	}
	if (key.printable()) {
		kout << key.character << flush;
	}
}
