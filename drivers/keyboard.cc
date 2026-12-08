#include "drivers/keyboard.h"
#include "arch/x86/ioapic.h"
#include "arch/x86/ps2.h"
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
		// The emergency exit must work even if no thread reads the keyboard
		if (key.special == Key::DELETE && key.has(Key::CTRL) && key.has(Key::ALT)) {
			Ps2::reboot();
		}
		if (count < BUFFER_SIZE) {
			buffer[(first + count) % BUFFER_SIZE] = key;
			++count;
			++unannounced;
		}  // else: drop the key, nobody is reading
	}
	return unannounced > 0;
}

void Keyboard::epilogue() {
	unsigned keys;
	{
		LockGuard<IrqSpinlock> hold(lock);
		keys = unannounced;
		unannounced = 0;
	}
	while (keys-- > 0) {
		available.signal();
	}
}

Key Keyboard::read() {
	available.wait();
	LockGuard<IrqSpinlock> hold(lock);
	Key key = buffer[first];
	first = (first + 1) % BUFFER_SIZE;
	--count;
	return key;
}
