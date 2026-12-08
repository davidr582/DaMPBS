#include "kernel/memory/paging.h"
#include "arch/x86/cpu.h"
#include "arch/x86/lapic.h"
#include "kernel/core.h"
#include "kernel/debug.h"
#include "kernel/guard.h"
#include "kernel/interrupts.h"
#include "kernel/memory/frames.h"
#include "kernel/sync/irqlock.h"
#include "kernel/vectors.h"

extern "C" uint64_t boot_page_pml4[512];  // boot/entry.asm

namespace {
	using Entry = uint64_t;
	constexpr Entry PRESENT = 1 << 0;
	constexpr Entry WRITABLE = 1 << 1;
	constexpr Entry WRITE_THROUGH = 1 << 3;
	constexpr Entry NO_CACHE = 1 << 4;
	constexpr Entry HUGE = 1 << 7;   // 2 MiB page in a page directory
	constexpr Entry ADDRESS_MASK = 0x000FFFFFFFFFF000;

	constexpr uintptr_t GIB = 1ull << 30;
	constexpr uintptr_t HUGE_PAGE_SIZE = 2ull << 20;
	constexpr size_t ENTRIES = 512;

	// Protects the tables of the stack region. Interrupts are off while it is held, so
	// the holder cannot be preempted (a thread waiting for it might hold the guard).
	IrqSpinlock lock;
	uintptr_t mapped_end = 4 * GIB;   // identity mapped so far (new tables must lie below)

	Entry* table(Entry entry) { return reinterpret_cast<Entry*>(entry & ADDRESS_MASK); }

	// Index into the table of `level` (3 = top level ... 0 = page table)
	unsigned index(uintptr_t address, unsigned level) { return (address >> (12 + 9 * level)) % ENTRIES; }

	Entry* newTable() {
		uintptr_t frame = Frames::allocate();
		if (frame == 0) {
			return nullptr;
		}
		kassert(frame + Paging::PAGE_SIZE <= mapped_end);
		auto* entries = reinterpret_cast<Entry*>(frame);
		for (size_t i = 0; i < ENTRIES; ++i) {
			entries[i] = 0;
		}
		return entries;
	}

	void reloadCr3() {
		uint64_t value;
		asm volatile("mov %%cr3, %0; mov %0, %%cr3" : "=r"(value)::"memory");
	}

	// Drop TLB entries of the executing core only
	void invalidate(uintptr_t address, size_t pages) {
		if (pages > 32) {
			reloadCr3();   // cheaper than many single invalidations
			return;
		}
		for (size_t i = 0; i < pages; ++i) {
			asm volatile("invlpg (%0)" ::"r"(address + i * Paging::PAGE_SIZE) : "memory");
		}
	}

	bool inStackRegion(uintptr_t address) {
		return address >= Paging::STACK_REGION && address < Paging::STACK_REGION + Paging::STACK_REGION_SIZE;
	}

	// Page table entry of a stack region address; missing tables are created if `create`
	Entry* pageEntry(uintptr_t address, bool create) {
		Entry* entries = boot_page_pml4;
		for (unsigned level = 3; level > 0; --level) {
			Entry& entry = entries[index(address, level)];
			if ((entry & PRESENT) == 0) {
				if (!create) {
					return nullptr;
				}
				Entry* next = newTable();
				if (next == nullptr) {
					return nullptr;
				}
				entry = reinterpret_cast<uintptr_t>(next) | PRESENT | WRITABLE;
			}
			kassert((entry & HUGE) == 0);
			entries = table(entry);
		}
		return &entries[index(address, 0)];
	}

	// TLB shootdown: the sender writes the request, interrupts all other cores and waits
	// until each has invalidated the pages. Only the holder of the guard sends one, so the
	// guard protects the request and no two shootdowns can wait for each other.
	struct {
		uintptr_t address;
		size_t pages;
		unsigned pending;   // cores that have not answered yet
	} shootdown;

	class ShootdownGate : public Gate {
	public:
		bool prologue(InterruptFrame&) override {
			invalidate(shootdown.address, shootdown.pages);
			__atomic_sub_fetch(&shootdown.pending, 1, __ATOMIC_RELEASE);
			return false;
		}
	} shootdown_gate;

	void flushEverywhere(uintptr_t address, size_t pages) {
		invalidate(address, pages);
		__atomic_store_n(&shootdown.pending, Core::online() - 1, __ATOMIC_RELAXED);
		shootdown.address = address;
		shootdown.pages = pages;
		LApic::sendIpiToOthers(Vector::TLB_SHOOTDOWN);   // the APIC write orders the stores above
		while (__atomic_load_n(&shootdown.pending, __ATOMIC_ACQUIRE) != 0) {
			CPU::relax();
		}
	}
}  // namespace

void Paging::init() {
	// Identity map memory beyond 4 GiB, one page directory (= 1 GiB) at a time
	Entry* pdpt = table(boot_page_pml4[0]);
	size_t gibs = (Frames::physicalEnd() + GIB - 1) / GIB;
	for (size_t gib = mapped_end / GIB; gib < gibs; ++gib) {
		Entry* directory = newTable();
		if (directory == nullptr) {
			panic("out of memory for page tables");
		}
		for (size_t i = 0; i < ENTRIES; ++i) {
			directory[i] = (gib * GIB + i * HUGE_PAGE_SIZE) | PRESENT | WRITABLE | HUGE;
		}
		pdpt[gib] = reinterpret_cast<uintptr_t>(directory) | PRESENT | WRITABLE;
		mapped_end = (gib + 1) * GIB;
	}

	// The top level entry of the stack region exists from the start: all cores share it
	Entry* stack_pdpt = newTable();
	if (stack_pdpt == nullptr) {
		panic("out of memory for page tables");
	}
	boot_page_pml4[index(STACK_REGION, 3)] = reinterpret_cast<uintptr_t>(stack_pdpt) | PRESENT | WRITABLE;
	reloadCr3();

	Interrupts::assign(Vector::TLB_SHOOTDOWN, shootdown_gate);
	dout() << "paging: identity mapped up to " << reinterpret_cast<void*>(mapped_end) << endl;
}

void Paging::protectNullPage() {
	kassert(Core::online() <= 1);   // other cores would need a shootdown
	Entry* directory = table(table(boot_page_pml4[0])[0]);
	Entry huge = directory[0];
	kassert(huge & HUGE);

	// Replace the first 2 MiB page by a table of 4 KiB pages with the same attributes
	Entry* pages = newTable();
	if (pages == nullptr) {
		panic("out of memory for page tables");
	}
	Entry flags = (huge & (WRITABLE | WRITE_THROUGH | NO_CACHE)) | PRESENT;
	for (size_t i = 1; i < ENTRIES; ++i) {
		pages[i] = (i * PAGE_SIZE) | flags;
	}
	pages[0] = 0;
	directory[0] = reinterpret_cast<uintptr_t>(pages) | PRESENT | WRITABLE;
	reloadCr3();
}

bool Paging::map(uintptr_t virtual_address, uintptr_t physical_address) {
	kassert(inStackRegion(virtual_address));
	LockGuard<IrqSpinlock> hold(lock);
	Entry* entry = pageEntry(virtual_address, true);
	if (entry == nullptr) {
		return false;
	}
	kassert((*entry & PRESENT) == 0);
	*entry = physical_address | PRESENT | WRITABLE;
	return true;
}

uintptr_t Paging::unmap(uintptr_t virtual_address) {
	kassert(inStackRegion(virtual_address));
	LockGuard<IrqSpinlock> hold(lock);
	Entry* entry = pageEntry(virtual_address, false);
	kassert(entry != nullptr && (*entry & PRESENT));
	uintptr_t frame = *entry & ADDRESS_MASK;
	*entry = 0;
	return frame;
}

void Paging::flush(uintptr_t virtual_address, size_t pages) {
	if (Core::online() <= 1) {
		invalidate(virtual_address, pages);
		return;
	}
	// The other cores answer in a prologue: we must not keep them waiting for us
	kassert(CPU::interruptsEnabled());
	if (Guard::active()) {
		flushEverywhere(virtual_address, pages);
	} else {
		GuardedSection section;   // also keeps this thread on its core meanwhile
		flushEverywhere(virtual_address, pages);
	}
}

bool Paging::isMapped(uintptr_t virtual_address) {
	Entry* entries = boot_page_pml4;
	for (unsigned level = 3;; --level) {
		Entry entry = entries[index(virtual_address, level)];
		if ((entry & PRESENT) == 0) {
			return false;
		}
		if (level == 0 || (entry & HUGE)) {
			return true;
		}
		entries = table(entry);
	}
}
