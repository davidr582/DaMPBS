#pragma once
// Formatted, buffered text output (a tiny replacement for std::ostream)

#include <stddef.h>
#include <stdint.h>

class OutStream {
public:
	enum class Base : uint8_t { BIN = 2, OCT = 8, DEC = 10, HEX = 16 };

	OutStream() = default;
	OutStream(const OutStream&) = delete;
	OutStream& operator=(const OutStream&) = delete;
	virtual ~OutStream() = default;

	// Hand all buffered characters to the device
	void flush();

	OutStream& operator<<(char c);
	OutStream& operator<<(const char* str);
	OutStream& operator<<(bool value);
	// uint8_t/int8_t are printed as numbers, only `char` as character
	OutStream& operator<<(signed char value) { return printSigned(value); }
	OutStream& operator<<(unsigned char value) { return printUnsigned(value); }
	OutStream& operator<<(short value) { return printSigned(value); }
	OutStream& operator<<(unsigned short value) { return printUnsigned(value); }
	OutStream& operator<<(int value) { return printSigned(value); }
	OutStream& operator<<(long value) { return printSigned(value); }
	OutStream& operator<<(long long value) { return printSigned(value); }
	OutStream& operator<<(unsigned value) { return printUnsigned(value); }
	OutStream& operator<<(unsigned long value) { return printUnsigned(value); }
	OutStream& operator<<(unsigned long long value) { return printUnsigned(value); }
	OutStream& operator<<(const void* pointer);
	OutStream& operator<<(OutStream& (*manipulator)(OutStream&)) { return manipulator(*this); }

	void setBase(Base base) { this->base = base; }

protected:
	// Device specific output of a chunk of characters
	virtual void emit(const char* str, size_t length) = 0;

private:
	static constexpr size_t BUFFER_SIZE = 128;
	char buffer[BUFFER_SIZE];
	size_t used = 0;
	Base base = Base::DEC;

	OutStream& printSigned(long long value);
	OutStream& printUnsigned(unsigned long long value);
};

// Manipulators
OutStream& endl(OutStream& out);   // newline + flush
OutStream& flush(OutStream& out);
OutStream& bin(OutStream& out);
OutStream& oct(OutStream& out);
OutStream& dec(OutStream& out);
OutStream& hex(OutStream& out);
