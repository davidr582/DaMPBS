#include "arch/x86/pic.h"
#include "arch/x86/io.h"

namespace {
	constexpr uint16_t MASTER_COMMAND = 0x20, MASTER_DATA = 0x21;
	constexpr uint16_t SLAVE_COMMAND = 0xA0, SLAVE_DATA = 0xA1;

	constexpr uint8_t ICW1_INIT_WITH_ICW4 = 0x11;
	constexpr uint8_t ICW4_8086_MODE = 0x01;

	// Vectors used if a (spurious) interrupt still arrives from a PIC
	constexpr uint8_t MASTER_VECTOR_BASE = 0xE0;
	constexpr uint8_t SLAVE_VECTOR_BASE = 0xE8;

	// Port 0x80 is unused: writing to it gives the old PICs time between commands
	void pause() { IO::out8(0x80, 0); }
}  // namespace

void Pic::disable() {
	IO::out8(MASTER_COMMAND, ICW1_INIT_WITH_ICW4); pause();
	IO::out8(SLAVE_COMMAND, ICW1_INIT_WITH_ICW4); pause();
	IO::out8(MASTER_DATA, MASTER_VECTOR_BASE); pause();
	IO::out8(SLAVE_DATA, SLAVE_VECTOR_BASE); pause();
	IO::out8(MASTER_DATA, 1 << 2); pause();   // slave is attached to line 2
	IO::out8(SLAVE_DATA, 2); pause();         // slave identity
	IO::out8(MASTER_DATA, ICW4_8086_MODE); pause();
	IO::out8(SLAVE_DATA, ICW4_8086_MODE); pause();

	IO::out8(MASTER_DATA, 0xFF);
	IO::out8(SLAVE_DATA, 0xFF);
}
