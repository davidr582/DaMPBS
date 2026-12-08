#include "kernel/memory/heap.h"
#include "arch/x86/cpu.h"
#include "kernel/config.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/memory/frames.h"
#include "kernel/sync/spinlock.h"

namespace {
	constexpr size_t MIN_CLASS_SIZE = 16;
	constexpr unsigned CACHE_LIMIT = 32;   // more free pieces in a core cache go back to the pool
	constexpr unsigned BATCH = 16;         // pieces moved between cache and pool at once

	// Every heap page starts with this header; free() finds it by rounding the pointer
	// down to the page. Objects follow it, so they are never page aligned themselves.
	struct PageHeader {
		enum Magic : uint32_t { SLAB = 0x51AB51AB, LARGE = 0x1A26E000 };
		uint32_t magic;
		uint32_t class_index;   // SLAB
		uint64_t pages;         // LARGE: number of frames
	};
	static_assert(sizeof(PageHeader) == 16);

	struct FreePiece {
		FreePiece* next;
	};

	// Free pieces of one class, shared by all cores
	struct Pool {
		Spinlock lock;   // taken with interrupts disabled only
		FreePiece* head = nullptr;
	};

	// Free pieces of one class kept by one core. Only that core touches it, with
	// interrupts disabled, so the thread cannot move to another core meanwhile.
	struct Cache {
		FreePiece* head = nullptr;
		unsigned count = 0;
	};

	Pool pools[Heap::CLASS_COUNT];
	Cache caches[Config::CPU_MAX][Heap::CLASS_COUNT];

	size_t small_objects = 0, small_bytes = 0, slab_pages = 0, large_objects = 0, large_pages = 0;

	void count(size_t& counter, long delta) { __atomic_add_fetch(&counter, delta, __ATOMIC_RELAXED); }

	size_t classSize(unsigned index) { return MIN_CLASS_SIZE << index; }

	unsigned classOf(size_t size) {
		unsigned index = 0;
		while (classSize(index) < size) {
			++index;
		}
		return index;
	}

	PageHeader* headerOf(void* pointer) {
		return reinterpret_cast<PageHeader*>(reinterpret_cast<uintptr_t>(pointer) & ~(Frames::SIZE - 1));
	}

	// Cut a fresh page into pieces and put them into the pool (pool lock held)
	bool growPool(unsigned index) {
		uintptr_t frame = Frames::allocate();
		if (frame == 0) {
			return false;
		}
		auto* header = reinterpret_cast<PageHeader*>(frame);
		header->magic = PageHeader::SLAB;
		header->class_index = index;
		header->pages = 1;
		size_t size = classSize(index);
		for (uintptr_t piece = frame + sizeof(PageHeader); piece + size <= frame + Frames::SIZE; piece += size) {
			auto* free_piece = reinterpret_cast<FreePiece*>(piece);
			free_piece->next = pools[index].head;
			pools[index].head = free_piece;
		}
		count(slab_pages, 1);
		return true;
	}

	// Move up to BATCH pieces from the pool into the cache (interrupts disabled)
	void refill(Cache& cache, unsigned index) {
		Pool& pool = pools[index];
		pool.lock.lock();
		if (pool.head == nullptr) {
			growPool(index);
		}
		for (unsigned i = 0; i < BATCH && pool.head != nullptr; ++i) {
			FreePiece* piece = pool.head;
			pool.head = piece->next;
			piece->next = cache.head;
			cache.head = piece;
			++cache.count;
		}
		pool.lock.unlock();
	}

	// Give BATCH pieces of a full cache back to the pool (interrupts disabled)
	void drain(Cache& cache, unsigned index) {
		Pool& pool = pools[index];
		pool.lock.lock();
		for (unsigned i = 0; i < BATCH; ++i) {
			FreePiece* piece = cache.head;
			cache.head = piece->next;
			--cache.count;
			piece->next = pool.head;
			pool.head = piece;
		}
		pool.lock.unlock();
	}

	void* allocateSmall(size_t size) {
		unsigned index = classOf(size);
		bool enabled = CPU::saveAndDisableInterrupts();
		Cache& cache = caches[Core::id()][index];
		if (cache.head == nullptr) {
			refill(cache, index);
		}
		FreePiece* piece = cache.head;
		if (piece != nullptr) {
			cache.head = piece->next;
			--cache.count;
		}
		CPU::restoreInterrupts(enabled);
		if (piece != nullptr) {
			count(small_objects, 1);
			count(small_bytes, static_cast<long>(classSize(index)));
		}
		return piece;
	}

	void freeSmall(void* pointer, unsigned index) {
		kassert(index < Heap::CLASS_COUNT);
		auto offset = reinterpret_cast<uintptr_t>(pointer) % Frames::SIZE;
		kassert(offset >= sizeof(PageHeader) && (offset - sizeof(PageHeader)) % classSize(index) == 0);

		auto* piece = static_cast<FreePiece*>(pointer);
		bool enabled = CPU::saveAndDisableInterrupts();
		Cache& cache = caches[Core::id()][index];
		piece->next = cache.head;
		cache.head = piece;
		if (++cache.count > CACHE_LIMIT) {
			drain(cache, index);
		}
		CPU::restoreInterrupts(enabled);
		count(small_objects, -1);
		count(small_bytes, -static_cast<long>(classSize(index)));
	}

	void* allocateLarge(size_t size) {
		size_t pages = (size + sizeof(PageHeader) + Frames::SIZE - 1) / Frames::SIZE;
		uintptr_t frame = Frames::allocate(pages);
		if (frame == 0) {
			return nullptr;
		}
		auto* header = reinterpret_cast<PageHeader*>(frame);
		header->magic = PageHeader::LARGE;
		header->class_index = 0;
		header->pages = pages;
		count(large_objects, 1);
		count(large_pages, static_cast<long>(pages));
		return header + 1;
	}

	void freeLarge(PageHeader* header) {
		size_t pages = header->pages;
		header->magic = 0;   // a second free() of the same object is caught
		Frames::free(reinterpret_cast<uintptr_t>(header), pages);
		count(large_objects, -1);
		count(large_pages, -static_cast<long>(pages));
	}
}  // namespace

void* Heap::allocate(size_t size) {
	if (size == 0) {
		size = 1;
	}
	return size <= SMALL_LIMIT ? allocateSmall(size) : allocateLarge(size);
}

void Heap::free(void* pointer) {
	if (pointer == nullptr) {
		return;
	}
	PageHeader* header = headerOf(pointer);
	switch (header->magic) {
		case PageHeader::SLAB:
			freeSmall(pointer, header->class_index);
			return;
		case PageHeader::LARGE:
			kassert(pointer == header + 1);
			freeLarge(header);
			return;
		default:
			panic("Heap::free: not a heap object (or freed twice)");
	}
}

Heap::Stats Heap::stats() {
	auto read = [](const size_t& counter) { return __atomic_load_n(&counter, __ATOMIC_RELAXED); };
	return Stats{read(small_objects), read(small_bytes), read(slab_pages), read(large_objects), read(large_pages)};
}

// ---------------------------------------------------------------------------
// C++ allocation functions

namespace {
	void* allocateOrPanic(size_t size) {
		void* pointer = Heap::allocate(size);
		if (pointer == nullptr) {
			panic("out of memory");
		}
		return pointer;
	}
}  // namespace

void* operator new(size_t size) { return allocateOrPanic(size); }
void* operator new[](size_t size) { return allocateOrPanic(size); }
void operator delete(void* pointer) noexcept { Heap::free(pointer); }
void operator delete[](void* pointer) noexcept { Heap::free(pointer); }
void operator delete(void* pointer, size_t) noexcept { Heap::free(pointer); }
void operator delete[](void* pointer, size_t) noexcept { Heap::free(pointer); }
