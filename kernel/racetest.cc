#include "kernel/racetest.h"
#include "arch/x86/lapic.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/interrupts.h"
#include "kernel/sync/spinlock.h"
#include "kernel/sync/ticketlock.h"
#include "kernel/vectors.h"

namespace {
	constexpr unsigned ROUNDS = 100000;

	enum Variant { PLAIN, ATOMIC, SPINLOCK, TICKETLOCK, VARIANTS };
	const char* const NAMES[VARIANTS] = {
	    "no protection ", "atomic add    ", "spin lock     ", "ticket lock   ",
	};

	inline uint64_t timestamp() {
		uint32_t low, high;
		asm volatile("rdtsc" : "=a"(low), "=d"(high));
		return (static_cast<uint64_t>(high) << 32) | low;
	}

	class RaceGate : public Gate {
	public:
		bool running = false;            // only changed at epilogue level
		unsigned participants = 0;

		bool prologue(InterruptFrame&) override {
			unsigned cpu = Core::id();
			uint64_t begin = timestamp();
			for (unsigned i = 0; i < ROUNDS; ++i) {
				// read-modify-write in three separate steps: updates of other cores get lost
				plain_counter = plain_counter + 1;
			}
			uint64_t t1 = timestamp();
			for (unsigned i = 0; i < ROUNDS; ++i) {
				__atomic_fetch_add(&atomic_counter, 1, __ATOMIC_RELAXED);
			}
			uint64_t t2 = timestamp();
			for (unsigned i = 0; i < ROUNDS; ++i) {
				spinlock.lock();
				spin_counter = spin_counter + 1;
				spinlock.unlock();
			}
			uint64_t t3 = timestamp();
			for (unsigned i = 0; i < ROUNDS; ++i) {
				ticketlock.lock();
				ticket_counter = ticket_counter + 1;
				ticketlock.unlock();
			}
			uint64_t t4 = timestamp();

			cycles[cpu][PLAIN] = t1 - begin;
			cycles[cpu][ATOMIC] = t2 - t1;
			cycles[cpu][SPINLOCK] = t3 - t2;
			cycles[cpu][TICKETLOCK] = t4 - t3;
			last[cpu] = __atomic_add_fetch(&finished, 1, __ATOMIC_ACQ_REL) == participants;
			return true;
		}

		void epilogue() override {
			unsigned cpu = Core::id();
			Core::out() << "race done" << endl;
			if (last[cpu]) {
				last[cpu] = false;
				report();
				reset();
			}
		}

	private:
		volatile uint64_t plain_counter = 0;
		uint64_t atomic_counter = 0;
		volatile uint64_t spin_counter = 0;
		volatile uint64_t ticket_counter = 0;
		Spinlock spinlock;
		Ticketlock ticketlock;
		unsigned finished = 0;
		bool last[Config::CPU_MAX] = {};
		uint64_t cycles[Config::CPU_MAX][VARIANTS] = {};

		void report() {
			uint64_t expected = static_cast<uint64_t>(participants) * ROUNDS;
			uint64_t results[VARIANTS] = {plain_counter, atomic_counter, spin_counter, ticket_counter};
			kout << endl << "race test: " << participants << " cores x " << ROUNDS << " increments = " << expected << endl;
			for (unsigned v = 0; v < VARIANTS; ++v) {
				uint64_t total_cycles = 0;
				for (unsigned cpu = 0; cpu < participants; ++cpu) {
					total_cycles += cycles[cpu][v];
				}
				kout << "  " << NAMES[v] << results[v] << (results[v] == expected ? "  ok    " : "  LOST! ")
				     << total_cycles / (static_cast<uint64_t>(participants) * ROUNDS) << " cycles/op" << endl;
			}
		}

		void reset() {
			plain_counter = 0;
			atomic_counter = 0;
			spin_counter = 0;
			ticket_counter = 0;
			__atomic_store_n(&finished, 0, __ATOMIC_RELEASE);
			running = false;
		}
	} race_gate;
}  // namespace

void RaceTest::init() { Interrupts::assign(Vector::RACE_TEST, race_gate); }

void RaceTest::start() {
	if (race_gate.running) {
		Core::out() << "race busy" << endl;
		return;
	}
	race_gate.running = true;
	race_gate.participants = Core::online();
	LApic::sendIpiToAll(Vector::RACE_TEST);
}
