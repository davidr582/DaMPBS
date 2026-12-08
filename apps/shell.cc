#include "apps/shell.h"
#include "apps/demo.h"
#include "arch/x86/lapic.h"
#include "drivers/keyboard.h"
#include "kernel/core.h"
#include "kernel/guard.h"
#include "kernel/racetest.h"
#include "kernel/thread/scheduler.h"
#include "kernel/vectors.h"

namespace {
	class ShellThread : public Thread {
	public:
		ShellThread() : Thread("shell") {}

		void action() override {
			for (;;) {
				Key key = keyboard.read();   // blocks: no busy waiting for input
				GuardedSection section;      // kout and the windows are shared
				handle(key);
			}
		}

	private:
		void handle(const Key& key) {
			switch (key.special) {
				case Key::F5:
					Demo::toggle(5);   // thread F, blocked on a semaphore
					return;
				case Key::F6:
					Demo::toggle(4);   // thread E, sleeping
					return;
				case Key::F7:
					Demo::toggle(0);   // thread A, running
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
					Core::out() << "shell here" << endl;
					return;
				default:
					break;
			}
			if (key.printable()) {
				kout << key.character << flush;
			}
		}
	} shell_thread;
}  // namespace

void Shell::start() {
	GuardedSection section;
	Scheduler::ready(shell_thread);
}
