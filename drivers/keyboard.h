#pragma once
// Keyboard driver: receives scan codes via interrupt and decodes them

#include "drivers/keydecoder.h"
#include "kernel/interrupts.h"

class Keyboard : public InterruptHandler {
public:
	// Set up the controller and route the keyboard interrupt to all cores
	void init();

	void handle(InterruptFrame& frame) override;

private:
	KeyDecoder decoder;

	void onKey(const Key& key);
};

extern Keyboard keyboard;
