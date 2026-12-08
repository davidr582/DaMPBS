#include "kernel/memory/frames.h"
#include "kernel/debug.h"
#include "kernel/multiboot.h"
#include "kernel/sync/irqlock.h"

extern "C" char kernel_begin[], kernel_end[];  // linker.ld

namespace {
	constexpr uintptr_t LOW_MEMORY_END = 1024 * 1024;           // BIOS data, trampoline, VGA
	constexpr uintptr_t BITMAP_LIMIT = 4ull << 30;              // boot page tables map 4 GiB
	constexpr uintptr_t PHYSICAL_LIMIT = 512ull << 30;          // one page directory pointer table
	constexpr size_t BITS = 64;

	IrqSpinlock lock;
	uint64_t* bitmap = nullptr;   // bit set = frame in use
	size_t frame_count = 0;       // frames covered by the bitmap
	size_t word_count = 0;
	size_t first_candidate = 0;   // no free frame lies in a word before this one
	size_t free_frames = 0;
	size_t usable_frames = 0;
	uintptr_t physical_end = 0;

	struct Range {
		uintptr_t begin, end;
	};

	// Memory the kernel must not hand out: its image and what the boot loader passed
	constexpr unsigned MAX_RESERVED = 32;
	Range reserved[MAX_RESERVED];
	unsigned reserved_count = 0;

	void reserve(uintptr_t begin, uintptr_t end) {
		if (reserved_count == MAX_RESERVED) {
			panic("too many reserved memory ranges");
		}
		reserved[reserved_count++] = {begin, end};
	}

	// For strings we do not know the length of without reading them: one page is plenty
	void reserveString(uint32_t address) { reserve(address, address + Frames::SIZE); }

	uintptr_t alignDown(uintptr_t value) { return value & ~(Frames::SIZE - 1); }
	uintptr_t alignUp(uintptr_t value) { return alignDown(value + Frames::SIZE - 1); }

	bool used(size_t frame) { return (bitmap[frame / BITS] >> (frame % BITS)) & 1; }

	void markUsed(size_t frame) {
		uint64_t bit = 1ull << (frame % BITS);
		if ((bitmap[frame / BITS] & bit) == 0) {
			bitmap[frame / BITS] |= bit;
			--free_frames;
		}
	}

	void markFree(size_t frame) {
		uint64_t bit = 1ull << (frame % BITS);
		if (bitmap[frame / BITS] & bit) {
			bitmap[frame / BITS] &= ~bit;
			++free_frames;
		}
	}

	void markRange(uintptr_t begin, uintptr_t end, bool in_use) {
		size_t first = begin / Frames::SIZE;
		size_t last = (end + Frames::SIZE - 1) / Frames::SIZE;   // whole frames for "used"
		if (!in_use) {
			first = alignUp(begin) / Frames::SIZE;                // only whole frames for "free"
			last = alignDown(end) / Frames::SIZE;
		}
		for (size_t frame = first; frame < last && frame < frame_count; ++frame) {
			in_use ? markUsed(frame) : markFree(frame);
		}
	}

	// Call `visit(begin, end)` for every usable memory region
	template <typename Visitor>
	void forEachUsableRegion(const Multiboot::Info& info, Visitor visit) {
		if (info.has(Multiboot::Info::HAS_MEMORY_MAP)) {
			uintptr_t entry = info.memory_map_address;
			uintptr_t end = entry + info.memory_map_length;
			while (entry < end) {
				const auto* region = reinterpret_cast<const Multiboot::MemoryRegion*>(entry);
				if (region->type == Multiboot::MemoryRegion::AVAILABLE && region->length > 0) {
					visit(region->base, region->base + region->length);
				}
				entry += region->size + sizeof(region->size);
			}
		} else if (info.has(Multiboot::Info::HAS_MEMORY)) {
			visit(LOW_MEMORY_END, LOW_MEMORY_END + uint64_t{info.mem_upper_kib} * 1024);
		} else {
			panic("boot loader passed no memory information");
		}
	}

	void collectReservedRanges(const Multiboot::Info& info) {
		reserve(0, LOW_MEMORY_END);
		reserve(reinterpret_cast<uintptr_t>(kernel_begin), reinterpret_cast<uintptr_t>(kernel_end));
		uintptr_t info_address = reinterpret_cast<uintptr_t>(&info);
		reserve(info_address, info_address + sizeof(info));
		if (info.has(Multiboot::Info::HAS_MEMORY_MAP)) {
			reserve(info.memory_map_address, info.memory_map_address + info.memory_map_length);
		}
		if (info.has(Multiboot::Info::HAS_CMDLINE)) {
			reserveString(info.cmdline);
		}
		if (info.has(Multiboot::Info::HAS_LOADER_NAME)) {
			reserveString(info.loader_name);
		}
		if (info.has(Multiboot::Info::HAS_MODULES)) {
			struct Module {
				uint32_t begin, end, string, reserved;
			};
			const auto* modules = reinterpret_cast<const Module*>(static_cast<uintptr_t>(info.module_address));
			reserve(info.module_address, info.module_address + info.module_count * sizeof(Module));
			for (uint32_t i = 0; i < info.module_count; ++i) {
				reserve(modules[i].begin, modules[i].end);
				if (modules[i].string != 0) {
					reserveString(modules[i].string);
				}
			}
		}
	}

	// First address >= `candidate` at which `size` bytes do not overlap a reserved range
	uintptr_t skipReserved(uintptr_t candidate, size_t size) {
		bool moved = true;
		while (moved) {
			moved = false;
			for (unsigned i = 0; i < reserved_count; ++i) {
				if (candidate < reserved[i].end && candidate + size > reserved[i].begin) {
					candidate = alignUp(reserved[i].end);
					moved = true;
				}
			}
		}
		return candidate;
	}
}  // namespace

void Frames::init(const Multiboot::Info& info) {
	collectReservedRanges(info);

	forEachUsableRegion(info, [](uintptr_t, uintptr_t end) {
		if (end > physical_end) {
			physical_end = end;
		}
	});
	if (physical_end > PHYSICAL_LIMIT) {
		dout() << "memory above " << (PHYSICAL_LIMIT >> 30) << " GiB is ignored" << endl;
		physical_end = PHYSICAL_LIMIT;
	}
	frame_count = physical_end / SIZE;
	word_count = (frame_count + BITS - 1) / BITS;
	size_t bitmap_size = word_count * sizeof(uint64_t);

	// The bitmap goes into the first usable place that is large enough
	forEachUsableRegion(info, [bitmap_size](uintptr_t begin, uintptr_t end) {
		if (bitmap != nullptr) {
			return;
		}
		uintptr_t candidate = skipReserved(alignUp(begin), bitmap_size);
		if (candidate + bitmap_size <= end && candidate + bitmap_size <= BITMAP_LIMIT) {
			bitmap = reinterpret_cast<uint64_t*>(candidate);
		}
	});
	if (bitmap == nullptr) {
		panic("no room for the page frame bitmap");
	}

	// Everything is in use, except the usable regions without the reserved ranges
	for (size_t word = 0; word < word_count; ++word) {
		bitmap[word] = ~0ull;
	}
	forEachUsableRegion(info, [](uintptr_t begin, uintptr_t end) { markRange(begin, end, false); });
	for (unsigned i = 0; i < reserved_count; ++i) {
		markRange(reserved[i].begin, reserved[i].end, true);
	}
	uintptr_t bitmap_address = reinterpret_cast<uintptr_t>(bitmap);
	markRange(bitmap_address, bitmap_address + bitmap_size, true);

	usable_frames = free_frames;
	dout() << "frame bitmap at " << bitmap << ": " << frame_count << " frames, " << free_frames << " free" << endl;
}

uintptr_t Frames::allocate(size_t count) {
	kassert(count > 0);
	LockGuard<IrqSpinlock> hold(lock);
	if (count > free_frames) {
		return 0;
	}

	// skip completely used words, then look for `count` free frames in a row
	size_t word = first_candidate;
	while (word < word_count && bitmap[word] == ~0ull) {
		++word;
	}
	first_candidate = word;

	size_t run_start = word * BITS;
	size_t run_length = 0;
	for (size_t frame = run_start; frame < frame_count; ++frame) {
		if (frame % BITS == 0 && run_length == 0 && bitmap[frame / BITS] == ~0ull) {
			frame += BITS - 1;   // whole word in use
			continue;
		}
		if (used(frame)) {
			run_length = 0;
			continue;
		}
		if (run_length == 0) {
			run_start = frame;
		}
		if (++run_length == count) {
			for (size_t i = run_start; i < run_start + count; ++i) {
				markUsed(i);
			}
			return run_start * SIZE;
		}
	}
	return 0;
}

void Frames::free(uintptr_t address, size_t count) {
	kassert(address % SIZE == 0 && address >= LOW_MEMORY_END);
	LockGuard<IrqSpinlock> hold(lock);
	size_t first = address / SIZE;
	kassert(first + count <= frame_count);
	for (size_t frame = first; frame < first + count; ++frame) {
		if (!used(frame)) {
			panic("page frame freed twice");
		}
		markFree(frame);
	}
	if (first / BITS < first_candidate) {
		first_candidate = first / BITS;
	}
}

size_t Frames::freeCount() { return __atomic_load_n(&free_frames, __ATOMIC_RELAXED); }

size_t Frames::usableCount() { return usable_frames; }

uintptr_t Frames::physicalEnd() { return physical_end; }
