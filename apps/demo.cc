#include "apps/demo.h"
#include "drivers/timer.h"
#include "kernel/console.h"
#include "kernel/core.h"
#include "kernel/guard.h"
#include "kernel/sync/bell.h"
#include "kernel/sync/semaphore.h"
#include "kernel/thread/scheduler.h"

namespace {
	constexpr unsigned WORK_PER_UPDATE = 200000;

	// A demo thread owning one line of the screen, drawn in the color of its current core
	class DemoThread : public Thread {
	public:
		DemoThread(const char* name, unsigned line) : Thread(name), line(line) {}

		// Set at epilogue level by Demo::toggleFirst(). A killed thread running on another
		// core may still get the guard once before the kill takes effect, so it checks this
		// flag instead of overwriting the "stopped" message.
		bool stopping = false;

		// Start drawing the line (guard held); write the text, then call finishLine()
		WindowStream& beginLine(unsigned cpu) {
			if (stopping) {
				out.window = CgaWindow(0, Console::APP_ROW + line, Cga::COLUMNS, 1, Cga::attribute(Cga::DARK_GREY));
				out << name() << "  stopped (its F key restarts it)";
			} else {
				out.window = CgaWindow(0, Console::APP_ROW + line, Cga::COLUMNS, 1, Console::coreColor(cpu));
				out << name() << "  ";
			}
			return out;
		}

		void finishLine() {
			out << flush;
			out.window.clearToEndOfLine();
		}

	protected:
		~DemoThread() = default;

	private:
		unsigned line;
		WindowStream out;
	};

	// Busy thread: counts, and shows how often it moved to another core
	class CounterThread : public DemoThread {
	public:
		using DemoThread::DemoThread;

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
			WindowStream& out = beginLine(cpu);
			if (!stopping) {
				out << "count " << count << "  on CPU " << cpu << "  moved " << moves << "x";
			}
			finishLine();
		}

	private:
		volatile uint64_t count = 0;
		uint64_t moves = 0;
		unsigned last_core = Thread::NO_CORE;
	};

	Semaphore second_passed;   // E signals it once a second, F waits for it

	// Sleeping thread: wakes up every 100 ms to show the time
	class ClockThread : public DemoThread {
	public:
		using DemoThread::DemoThread;

		void action() override {
			for (unsigned wakeups = 1;; ++wakeups) {
				Bellringer::sleep(100);
				GuardedSection section;
				uint64_t tenths = timer.now() * Timer::INTERVAL_US / 100000;
				unsigned cpu = Core::id();
				WindowStream& out = beginLine(cpu);
				if (!stopping) {
					out << "time " << tenths / 600 << ':' << (tenths / 10 % 60 < 10 ? "0" : "") << tenths / 10 % 60
					    << '.' << tenths % 10 << "  (sleeps 100 ms, woke on CPU " << cpu << ')';
				}
				finishLine();
				if (wakeups % 10 == 0) {
					second_passed.signal();
				}
			}
		}
	};

	// Blocked thread: waits for the semaphore signalled by the clock
	class WaiterThread : public DemoThread {
	public:
		using DemoThread::DemoThread;

		void action() override {
			for (unsigned count = 1;; ++count) {
				second_passed.wait();
				GuardedSection section;
				unsigned cpu = Core::id();
				WindowStream& out = beginLine(cpu);
				if (!stopping) {
					out << "woken " << count << "x by thread E via semaphore, on CPU " << cpu;
				}
				finishLine();
			}
		}
	};

	CounterThread thread_a("thread A", 0), thread_b("thread B", 1), thread_c("thread C", 2), thread_d("thread D", 3);
	ClockThread thread_e("thread E", 4);
	WaiterThread thread_f("thread F", 5);

	DemoThread* const threads[] = {&thread_a, &thread_b, &thread_c, &thread_d, &thread_e, &thread_f};
	static_assert(sizeof(threads) / sizeof(threads[0]) <= Console::APP_ROWS);
}  // namespace

void Demo::start() {
	GuardedSection section;
	for (DemoThread* thread : threads) {
		Scheduler::ready(*thread);
	}
}

void Demo::toggle(unsigned index) {
	if (index >= sizeof(threads) / sizeof(threads[0])) {
		return;
	}
	DemoThread& thread = *threads[index];
	if (thread.state() == Thread::State::EXITED) {
		thread.stopping = false;
		thread.reset();
		Scheduler::ready(thread);
	} else {
		// update the screen first: if the thread runs on this very core, kill() does not return
		thread.stopping = true;
		thread.beginLine(Core::id());
		thread.finishLine();
		Scheduler::kill(thread);
	}
}
