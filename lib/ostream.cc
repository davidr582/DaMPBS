#include "lib/ostream.h"

void OutStream::flush() {
	if (used > 0) {
		emit(buffer, used);
		used = 0;
	}
}

OutStream& OutStream::operator<<(char c) {
	if (used == BUFFER_SIZE) {
		flush();
	}
	buffer[used++] = c;
	return *this;
}

OutStream& OutStream::operator<<(const char* str) {
	if (str == nullptr) {
		return *this << "(null)";
	}
	while (*str != '\0') {
		*this << *str++;
	}
	return *this;
}

OutStream& OutStream::operator<<(bool value) { return *this << (value ? "true" : "false"); }

OutStream& OutStream::operator<<(const void* pointer) {
	Base previous = base;
	base = Base::HEX;
	printUnsigned(reinterpret_cast<uintptr_t>(pointer));
	base = previous;
	return *this;
}

OutStream& OutStream::printSigned(long long value) {
	// Negative numbers only get a sign in decimal; other bases show the raw bits
	if (value < 0 && base == Base::DEC) {
		*this << '-';
		return printUnsigned(0ULL - static_cast<unsigned long long>(value));
	}
	return printUnsigned(static_cast<unsigned long long>(value));
}

OutStream& OutStream::printUnsigned(unsigned long long value) {
	switch (base) {
		case Base::BIN: *this << "0b"; break;
		case Base::OCT: *this << '0'; break;
		case Base::HEX: *this << "0x"; break;
		case Base::DEC: break;
	}

	char digits[64];
	unsigned count = 0;
	unsigned radix = static_cast<unsigned>(base);
	do {
		unsigned digit = static_cast<unsigned>(value % radix);
		digits[count++] = static_cast<char>(digit < 10 ? '0' + digit : 'a' + digit - 10);
		value /= radix;
	} while (value != 0);

	while (count > 0) {
		*this << digits[--count];
	}
	return *this;
}

OutStream& endl(OutStream& out) {
	out << '\n';
	out.flush();
	return out;
}

OutStream& flush(OutStream& out) {
	out.flush();
	return out;
}

OutStream& bin(OutStream& out) {
	out.setBase(OutStream::Base::BIN);
	return out;
}

OutStream& oct(OutStream& out) {
	out.setBase(OutStream::Base::OCT);
	return out;
}

OutStream& dec(OutStream& out) {
	out.setBase(OutStream::Base::DEC);
	return out;
}

OutStream& hex(OutStream& out) {
	out.setBase(OutStream::Base::HEX);
	return out;
}
