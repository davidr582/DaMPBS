#pragma once
// Snake: a full-screen game running in a thread of its own
//
// The game captures the screen (see Cga::capture), so the rest of the system keeps
// running and writing in the background. The shell hands all keys to the game while
// it runs. Graphics: every text cell shows two square "pixels" using half blocks, which
// gives a field of 80 x 48 pixels below a status line.

#include "drivers/key.h"

namespace Snake {
	// Start the game (holding the guard); does nothing if it runs already
	void start();
	// Whether the game runs and wants all key presses (holding the guard)
	bool running();
	// Hand a key press to the game (holding the guard)
	void input(const Key& key);
}  // namespace Snake
