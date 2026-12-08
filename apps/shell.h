#pragma once
// The "shell": a thread that reads the keyboard, echoes typed text and runs the test functions

namespace Shell {
	// Hand the shell thread to the scheduler
	void start();
}  // namespace Shell
