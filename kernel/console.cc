#include "kernel/console.h"
#include "kernel/core.h"

namespace {
	const uint8_t CORE_COLORS[] = {
	    Cga::attribute(Cga::LIGHT_GREEN), Cga::attribute(Cga::LIGHT_CYAN), Cga::attribute(Cga::YELLOW),
	    Cga::attribute(Cga::LIGHT_MAGENTA), Cga::attribute(Cga::LIGHT_RED), Cga::attribute(Cga::LIGHT_BLUE),
	    Cga::attribute(Cga::WHITE), Cga::attribute(Cga::BROWN),
	};
	constexpr uint8_t SEPARATOR = Cga::attribute(Cga::BLACK, Cga::LIGHT_GREY);
}  // namespace

uint8_t Console::coreColor(unsigned cpu) { return CORE_COLORS[cpu % sizeof(CORE_COLORS)]; }

void Console::createCoreWindows(unsigned cpu_count) {
	const unsigned status_row = MAIN_ROWS + 1;
	const unsigned top = status_row + 1;
	const unsigned height = Cga::ROWS - top;
	const unsigned width = Cga::COLUMNS / cpu_count;

	for (unsigned x = 0; x < Cga::COLUMNS; ++x) {
		Cga::put(x, MAIN_ROWS, ' ', SEPARATOR);
	}

	for (unsigned cpu = 0; cpu < cpu_count; ++cpu) {
		unsigned left = cpu * width;
		// label "CPU n" in the separator row
		const char label[] = {'C', 'P', 'U', ' ', static_cast<char>(cpu < 10 ? '0' + cpu : 'A' + cpu - 10)};
		for (unsigned i = 0; i < sizeof(label) && i < width; ++i) {
			Cga::put(left + 1 + i, MAIN_ROWS, label[i], SEPARATOR);
		}

		// one column of space between neighbouring windows
		unsigned inner_width = cpu + 1 < cpu_count ? width - 1 : Cga::COLUMNS - left;
		uint8_t color = coreColor(cpu);
		CgaWindow& window = Core::local(cpu).out.window;
		window = CgaWindow(left, top, inner_width, height, color);
		window.clear();

		CgaWindow& status = Core::local(cpu).status.window;
		status = CgaWindow(left, status_row, inner_width, 1, Cga::attribute(Cga::DARK_GREY));
		status.clear();
	}
}
