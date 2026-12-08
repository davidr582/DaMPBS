#pragma once
// Keyboard driver
//
// prologue: fetch scan codes from the controller, decode them, buffer the keys
// epilogue: announce the new keys through a semaphore
// read():   threads block until a key is available

#include "drivers/keydecoder.h"
#include "kernel/interrupts.h"
#include "kernel/sync/irqlock.h"
#include "kernel/sync/semaphore.h"

class Keyboard : public Gate {
public:
	// Set up the controller and route the keyboard interrupt to all cores
	void init();

	// Next key press; blocks the calling thread until there is one (level 0)
	Key read();

	bool prologue(InterruptFrame& frame) override;
	void epilogue() override;

private:
	static constexpr unsigned BUFFER_SIZE = 32;

	// The interrupt may arrive on any core: the decoder state and the buffer are shared
	IrqSpinlock lock;
	KeyDecoder decoder;
	Key buffer[BUFFER_SIZE];
	unsigned first = 0, count = 0;
	unsigned unannounced = 0;      // keys stored by prologues, not yet signalled

	Semaphore available;           // one unit per key in the buffer (guard)
};

extern Keyboard keyboard;
