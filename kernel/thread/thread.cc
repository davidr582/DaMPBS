#include "kernel/thread/thread.h"
#include "kernel/debug.h"
#include "kernel/guard.h"
#include "kernel/memory/stacks.h"
#include "kernel/thread/scheduler.h"

extern "C" void thread_kickoff();  // arch/x86/context.asm

Thread::Thread(const char* name) : thread_name(name) {}

Thread::~Thread() {
	kassert(thread_state == State::NEW || thread_state == State::EXITED);
	kassert(running_on == NO_CORE);
	if (stack_top != 0) {
		KernelStacks::free(stack_top);
	}
}

// Build the stack so that the first context_switch to this thread "returns" into
// thread_kickoff, with the Thread* in r12 (see arch/x86/context.asm)
void Thread::prepareStack() {
	if (stack_top == 0) {
		stack_top = KernelStacks::allocate();
		if (stack_top == 0) {
			panic("out of memory for a thread stack");
		}
	}
	auto* top = reinterpret_cast<uint64_t*>(stack_top);  // 16-byte aligned
	uint64_t* sp = top - 2;              // keep 16 bytes free; sp stays 16-byte aligned

	*--sp = reinterpret_cast<uint64_t>(thread_kickoff);   // return address of context_switch
	*--sp = 0;                                            // rbx
	*--sp = 0;                                            // rbp
	*--sp = reinterpret_cast<uint64_t>(this);             // r12
	*--sp = 0;                                            // r13
	*--sp = 0;                                            // r14
	*--sp = 0;                                            // r15
	saved_rsp = reinterpret_cast<uint64_t>(sp);
}

void Thread::reset() {
	kassert(thread_state == State::EXITED || thread_state == State::NEW);
	thread_state = State::NEW;   // Scheduler::ready() rebuilds the stack
	kill_requested = false;
	next = nullptr;
	waiting_in = nullptr;
}

// Every thread starts here, still inside the guard of the core that switched to it
void threadEntry(Thread* thread) {
	Scheduler::finishSwitch();
	Guard::leave();
	thread->action();
	Guard::enter();
	Scheduler::exit();
}

extern "C" [[noreturn]] void thread_entry(Thread* thread) {
	threadEntry(thread);
	__builtin_unreachable();
}
