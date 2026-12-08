#include "kernel/interrupts.h"
#include "arch/x86/idt.h"
#include "arch/x86/lapic.h"
#include "kernel/debug.h"
#include "kernel/vectors.h"

namespace {
	InterruptHandler* handlers[256] = {};

	const char* const EXCEPTION_NAMES[Vector::EXCEPTION_COUNT] = {
	    "divide error", "debug", "non-maskable interrupt", "breakpoint",
	    "overflow", "bound range exceeded", "invalid opcode", "device not available",
	    "double fault", "coprocessor segment overrun", "invalid TSS", "segment not present",
	    "stack-segment fault", "general protection fault", "page fault", "reserved",
	    "x87 floating point error", "alignment check", "machine check", "SIMD floating point error",
	    "virtualization exception", "control protection exception", "reserved", "reserved",
	    "reserved", "reserved", "reserved", "reserved",
	    "hypervisor injection", "VMM communication", "security exception", "reserved",
	};

	uint64_t readCr2() {
		uint64_t value;
		asm volatile("mov %%cr2, %0" : "=r"(value));
		return value;
	}

	void dumpFrame(OutStream& out, const InterruptFrame& frame) {
		out << hex;
		out << "  rip=" << frame.rip << " cs=" << frame.cs << " rflags=" << frame.rflags << endl;
		out << "  rsp=" << frame.rsp << " ss=" << frame.ss << " error=" << frame.error_code << endl;
		out << "  rax=" << frame.rax << " rbx=" << frame.rbx << " rcx=" << frame.rcx << " rdx=" << frame.rdx << endl;
		out << "  rsi=" << frame.rsi << " rdi=" << frame.rdi << " rbp=" << frame.rbp << endl;
		out << "  r8=" << frame.r8 << " r9=" << frame.r9 << " r10=" << frame.r10 << " r11=" << frame.r11 << endl;
		out << "  r12=" << frame.r12 << " r13=" << frame.r13 << " r14=" << frame.r14 << " r15=" << frame.r15 << endl;
		out << dec;
	}

	// Without a registered handler, every exception is fatal
	[[noreturn]] void unhandledException(const InterruptFrame& frame) {
		const char* name = EXCEPTION_NAMES[frame.vector];
		kout << endl << "EXCEPTION " << dec << frame.vector << ": " << name << " on APIC " << LApic::id() << endl;
		if (frame.vector == Vector::PAGE_FAULT) {
			kout << "  faulting address: " << reinterpret_cast<void*>(readCr2()) << endl;
		}
		dumpFrame(kout, frame);
		panic(name);
	}
}  // namespace

void Interrupts::init() {
	Idt::init();
	initCurrentCore();
}

void Interrupts::initCurrentCore() { Idt::load(); }

void Interrupts::assign(uint8_t vector, InterruptHandler& handler) { handlers[vector] = &handler; }

// Called from arch/x86/interrupt_entry.asm for every interrupt
extern "C" void interrupt_dispatch(InterruptFrame* frame) {
	auto vector = static_cast<uint8_t>(frame->vector);
	InterruptHandler* handler = handlers[vector];

	if (vector < Vector::EXCEPTION_COUNT) {
		if (handler == nullptr) {
			unhandledException(*frame);
		}
		handler->handle(*frame);
		return;  // exceptions are not acknowledged at the APIC
	}

	if (vector == Vector::SPURIOUS || (vector >= Vector::PIC_FIRST && vector <= Vector::PIC_LAST)) {
		return;  // spurious: must not be acknowledged
	}

	if (handler != nullptr) {
		handler->handle(*frame);
	} else {
		dout << "unexpected interrupt " << dec << vector << " on APIC " << LApic::id() << endl;
	}
	LApic::endOfInterrupt();
}
