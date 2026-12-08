#pragma once
// The Guard: protects the kernel's shared state and serializes all epilogues
//
// Levels of every core:
//   level 0         normal code, may be interrupted at any time
//   epilogue level  holding the guard (big kernel lock); only one core at a time
//   prologue level  interrupt handler with interrupts disabled
//
// An interrupt on a core that is already at epilogue level only queues its epilogue;
// that core runs it when it leaves the guard. Otherwise the interrupted core acquires
// the guard itself (waiting for other cores if necessary) and runs the epilogue directly.

class Gate;

namespace Guard {
	// Level 0 -> epilogue level (waits until no other core holds the guard).
	// Enables interrupts: they are always on at level 0 and epilogue level.
	void enter();
	// Run all epilogues queued on this core, then back to level 0 (interrupts enabled).
	// With threads this may happen on a different core than enter().
	void leave();
	// Is the executing core at epilogue level?
	bool active();
	// Called by the interrupt dispatcher (interrupts disabled) after a prologue asked for its epilogue
	void relay(Gate& gate);
}  // namespace Guard

// RAII helper: holds the guard for the lifetime of a scope
class GuardedSection {
public:
	GuardedSection() { Guard::enter(); }
	~GuardedSection() { Guard::leave(); }
	GuardedSection(const GuardedSection&) = delete;
	GuardedSection& operator=(const GuardedSection&) = delete;
};
