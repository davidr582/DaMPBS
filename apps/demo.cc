#include "apps/demo.h"
#include "kernel/console.h"
#include "kernel/core.h"
#include "kernel/guard.h"
#include "kernel/thread/scheduler.h"

namespace {
	constexpr unsigned WORK_PER_UPDATE = 200000;

	class CounterThread : public Thread {
	public:
		CounterThread(const char* name, unsigned line) : Thread(name), line(line) {}

		// Set at epilogue level by Demo::toggleFirst(). A killed thread running on another
		// core may still get the guard once before the kill takes effect, so it checks this
		// flag instead of overwriting the "stopped" message.
		bool stopping = false;

		void action() override {
			count = 0;
			moves = 0;
			last_core = Thread::NO_CORE;
			for (;;) {
				// some work outside the guard: here all cores run in parallel
				for (unsigned i = 0; i < WORK_PER_UPDATE; ++i) {
					count = count + 1;
				}

				GuardedSection section;   // the screen is shared
				unsigned cpu = Core::id();
				if (cpu != last_core) {
					if (last_core != Thread::NO_CORE) {
						++moves;
					}
					last_core = cpu;
				}
				show(cpu);
			}
		}

		void show(unsigned cpu) {
			WindowStream out;
			if (stopping) {
				out.window = CgaWindow(0, Console::APP_ROW + line, Cga::COLUMNS, 1, Cga::attribute(Cga::DARK_GREY));
				out << name() << "  stopped (F7 restarts it)" << flush;
			} else {
				out.window = CgaWindow(0, Console::APP_ROW + line, Cga::COLUMNS, 1, Console::coreColor(cpu));
				out << name() << "  count " << count << "  on CPU " << cpu << "  moved " << moves << "x" << flush;
			}
			out.window.clearToEndOfLine();
		}

	private:
		unsigned line;
		volatile uint64_t count = 0;
		uint64_t moves = 0;
		unsigned last_core = Thread::NO_CORE;
	};

	CounterThread threads[] = {
	    {"thread A", 0}, {"thread B", 1}, {"thread C", 2}, {"thread D", 3}, {"thread E", 4}, {"thread F", 5},
	};
	static_assert(sizeof(threads) / sizeof(threads[0]) <= Console::APP_ROWS);
}  // namespace

void Demo::start() {
	GuardedSection section;
	for (CounterThread& thread : threads) {
		Scheduler::ready(thread);
	}
}

void Demo::toggleFirst() {
	CounterThread& thread = threads[0];
	if (thread.state() == Thread::State::EXITED) {
		thread.stopping = false;
		thread.reset();
		Scheduler::ready(thread);
	} else {
		// update the screen first: if the thread runs on this very core, kill() does not return
		thread.stopping = true;
		thread.show(Core::id());
		Scheduler::kill(thread);
	}
}
