#include "apps/memtest.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/guard.h"
#include "kernel/memory/frames.h"
#include "kernel/memory/heap.h"
#include "kernel/memory/stacks.h"
#include "kernel/thread/scheduler.h"

namespace {
	constexpr unsigned OPERATIONS = 20000;
	constexpr unsigned SLOTS = 64;           // objects a worker holds at most
	constexpr unsigned EXTRA_WORKERS = 2;    // more workers than cores: they get preempted

	// Shared results, protected by the guard
	bool running = false;
	unsigned workers_started = 0;
	unsigned workers_done = 0;
	unsigned total_errors = 0;
	unsigned total_failures = 0;
	uint32_t cores_used = 0;

	class StressWorker : public Thread {
	public:
		explicit StressWorker(unsigned number) : Thread("stress"), number(number), state(0x9E3779B97F4A7C15ull * (number + 1)) {}

		void action() override {
			for (unsigned op = 0; op < OPERATIONS; ++op) {
				Slot& slot = slots[random() % SLOTS];
				if (slot.data != nullptr) {
					release(slot);
				} else {
					acquire(slot);
				}
				// may be outdated as soon as it is read: only a hint which cores took part
				__atomic_or_fetch(&used, 1u << Core::id(), __ATOMIC_RELAXED);
			}
			for (Slot& slot : slots) {
				if (slot.data != nullptr) {
					release(slot);
				}
			}
			report();
		}

	private:
		struct Slot {
			uint8_t* data = nullptr;
			size_t size = 0;
			uint8_t pattern = 0;
		};

		unsigned number;
		uint64_t state;   // xorshift random generator
		Slot slots[SLOTS];
		unsigned errors = 0;
		unsigned failures = 0;
		uint32_t used = 0;

		uint64_t random() {
			state ^= state << 13;
			state ^= state >> 7;
			state ^= state << 17;
			return state;
		}

		// Mostly small objects, every tenth one large (beyond Heap::SMALL_LIMIT)
		size_t randomSize() {
			if (random() % 10 == 0) {
				return Heap::SMALL_LIMIT + 1 + random() % (12 * 1024);
			}
			return 1 + random() % Heap::SMALL_LIMIT;
		}

		void acquire(Slot& slot) {
			size_t size = randomSize();
			auto* data = static_cast<uint8_t*>(Heap::allocate(size));
			if (data == nullptr) {
				++failures;
				return;
			}
			slot = Slot{data, size, static_cast<uint8_t>(random())};
			for (size_t i = 0; i < size; ++i) {
				data[i] = static_cast<uint8_t>(slot.pattern + i * 31);
			}
		}

		// Another thread writing into our memory (or the heap handing it out twice) shows here
		void release(Slot& slot) {
			for (size_t i = 0; i < slot.size; ++i) {
				if (slot.data[i] != static_cast<uint8_t>(slot.pattern + i * 31)) {
					++errors;
					break;
				}
			}
			Heap::free(slot.data);
			slot = Slot{};
		}

		void report() {
			GuardedSection section;
			dout() << "stress worker " << number << ": " << errors << " errors, " << failures << " failed allocations"
			       << endl;
			total_errors += errors;
			total_failures += failures;
			cores_used |= used;
			if (++workers_done == workers_started) {
				kout << "stress done: " << workers_started << " threads x " << OPERATIONS << " ops, "
				     << total_errors << " errors, " << total_failures << " failed, CPUs";
				for (unsigned cpu = 0; cpu < Config::CPU_MAX; ++cpu) {
					if (cores_used & (1u << cpu)) {
						kout << ' ' << cpu;
					}
				}
				kout << endl;
				running = false;
			}
		}
	};

	// Recurses with big stack frames until the stack is full
	class DeepThread : public Thread {
	public:
		DeepThread() : Thread("deep recursion") {}

		void action() override { recurse(0); }

	private:
		__attribute__((noinline)) static unsigned recurse(unsigned depth) {
			volatile uint8_t frame[512];
			frame[0] = static_cast<uint8_t>(depth);
			if (depth > 1000000) {   // never reached: a stack has room for ~30 such frames
				return 0;
			}
			return recurse(depth + 1) + frame[0];   // no tail call: the frame must stay
		}
	};
}  // namespace

void MemTest::startStress() {
	kassert(Guard::active());
	if (running) {
		kout << "stress test still running" << endl;
		return;
	}
	running = true;
	workers_done = 0;
	total_errors = 0;
	total_failures = 0;
	cores_used = 0;
	workers_started = Core::online() + EXTRA_WORKERS;
	kout << "stress test: " << workers_started << " threads allocate and free memory..." << endl;
	for (unsigned i = 0; i < workers_started; ++i) {
		Scheduler::spawn(new StressWorker(i));
	}
}

void MemTest::showStats() {
	Heap::Stats heap = Heap::stats();
	size_t free_frames = Frames::freeCount();
	kout << "frames: " << free_frames << " of " << Frames::usableCount() << " free ("
	     << free_frames * Frames::SIZE / (1024 * 1024) << " MiB), stacks: " << KernelStacks::inUse() << endl;
	kout << "heap: " << heap.small_objects << " small (" << heap.small_bytes << " B in " << heap.slab_pages
	     << " pages), " << heap.large_objects << " large (" << heap.large_pages << " pages)" << endl;
}

void MemTest::startStackOverflow() {
	kout << "thread 'deep recursion' fills its stack..." << endl;
	Scheduler::spawn(new DeepThread());
}
