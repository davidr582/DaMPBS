#pragma once
// Keyboard driver
//
// prologue: fetch scan codes from the controller, decode them, buffer the keys
// epilogue: take the keys out of the buffer and act on them

#include "drivers/keydecoder.h"
#include "kernel/interrupts.h"
#include "kernel/sync/irqlock.h"

class Keyboard : public Gate {
public:
	// Set up the controller and route the keyboard interrupt to all cores
	void init();

	bool prologue(InterruptFrame& frame) override;
	void epilogue() override;

private:
	static constexpr unsigned BUFFER_SIZE = 32;

	// The interrupt may arrive on any core: the decoder state and the buffer are shared
	IrqSpinlock lock;
	KeyDecoder decoder;
	Key buffer[BUFFER_SIZE];
	unsigned first = 0, count = 0;

	bool take(Key& key);
	void onKey(const Key& key);
};

extern Keyboard keyboard;
