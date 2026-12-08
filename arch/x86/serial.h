#pragma once
// Polling driver for a 16550-compatible UART (output only for now)

#include <stdint.h>

class SerialPort {
public:
	enum Port : uint16_t { COM1 = 0x3F8, COM2 = 0x2F8, COM3 = 0x3E8, COM4 = 0x2E8 };

	explicit constexpr SerialPort(Port port = COM1) : base(port) {}

	// Configure 8N1 with the given baud rate; returns false if no UART responds
	bool init(uint32_t baud = 115200);

	void write(char c);
	void write(const char* str, unsigned long length);

private:
	enum Register : uint16_t {
		DATA = 0,           // DLAB=0: transmit/receive buffer
		INTERRUPT_ENABLE = 1,
		DIVISOR_LOW = 0,    // DLAB=1
		DIVISOR_HIGH = 1,   // DLAB=1
		FIFO_CONTROL = 2,
		LINE_CONTROL = 3,
		MODEM_CONTROL = 4,
		LINE_STATUS = 5,
		SCRATCH = 7,
	};

	uint16_t base;
	bool present = false;

	void set(Register reg, uint8_t value);
	uint8_t get(Register reg);
};
