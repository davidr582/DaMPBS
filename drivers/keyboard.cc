#include "drivers/keyboard.h"
#include "apps/demo.h"
#include "arch/x86/ioapic.h"
#include "arch/x86/lapic.h"
#include "arch/x86/ps2.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/racetest.h"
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

bool Keyboard::prologue(InterruptFrame&) {
	LockGuard<IrqSpinlock> hold(lock);
	uint8_t byte;
	Key key;
	while (Ps2::readKeyboard(byte)) {
		if (!decoder.feed(byte, key)) {
			continue;
		}
		// The emergency exit must work even if epilogues are stuck
		if (key.special == Key::DELETE && key.has(Key::CTRL) && key.has(Key::ALT)) {
			Ps2::reboot();
		}
		if (count < BUFFER_SIZE) {
			buffer[(first + count) % BUFFER_SIZE] = key;
			++count;
		}  // else: drop the key, nobody is reading
	}
	return count > 0;
}

bool Keyboard::take(Key& key) {
	LockGuard<IrqSpinlock> hold(lock);
	if (count == 0) {
		return false;
	}
	key = buffer[first];
	first = (first + 1) % BUFFER_SIZE;
	--count;
	return true;
}

void Keyboard::epilogue() {
	Key key;
	while (take(key)) {
		onKey(key);
	}
}

// For now: echo on the console and a few test functions (a reading API follows with threads)
void Keyboard::onKey(const Key& key) {
	switch (key.special) {
		case Key::F7:
			Demo::toggleFirst();
			return;
		case Key::F8:
			RaceTest::start();
			return;
		case Key::F9:
			Core::out() << "ping others" << endl;
			LApic::sendIpiToOthers(Vector::PING);
			return;
		case Key::F10:
			// beyond the identity mapped 4 GiB: fatal page fault
			*reinterpret_cast<volatile uint64_t*>(0x123400000000) = 42;
			return;
		case Key::F11:
			asm volatile("int3");  // exercise the exception path
			return;
		case Key::F12:
			Core::out() << "keyboard IRQ" << endl;
			return;
		default:
			break;
	}
	if (key.printable()) {
		kout << key.character << flush;
	}
}
