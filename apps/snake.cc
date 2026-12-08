#include "apps/snake.h"
#include "arch/x86/cga.h"
#include "kernel/core.h"
#include "kernel/guard.h"
#include "kernel/sync/bell.h"
#include "kernel/thread/scheduler.h"
#include "lib/ostream.h"

namespace {
	constexpr unsigned WIDTH = Cga::COLUMNS;            // pixels
	constexpr unsigned HEIGHT = (Cga::ROWS - 1) * 2;    // row 0 of the screen is the status line
	constexpr unsigned START_LENGTH = 4;
	constexpr unsigned GROWTH_PER_FOOD = 3;
	constexpr unsigned SLOWEST_TICK_MS = 100;
	constexpr unsigned FASTEST_TICK_MS = 40;

	enum Pixel : uint8_t { EMPTY, WALL, BODY, HEAD, FOOD };

	// Background colors can only be the 8 dark ones, so the colors that often share a
	// text cell with another one (wall, body) are dark ones: see drawCell()
	constexpr Cga::Color PIXEL_COLORS[] = {Cga::BLACK, Cga::LIGHT_GREY, Cga::GREEN, Cga::LIGHT_GREEN, Cga::LIGHT_RED};

	enum class Direction : uint8_t { UP, DOWN, LEFT, RIGHT };

	bool opposite(Direction a, Direction b) {
		return (a == Direction::UP && b == Direction::DOWN) || (a == Direction::DOWN && b == Direction::UP) ||
		       (a == Direction::LEFT && b == Direction::RIGHT) || (a == Direction::RIGHT && b == Direction::LEFT);
	}

	struct Point {
		uint8_t x, y;
		bool operator==(const Point&) const = default;
	};

	// Key presses for the game, written by the shell and read by the game thread.
	// Both only touch them while holding the guard.
	struct Input {
		Direction turns[2];   // up to two quick turns within one step
		unsigned turn_count = 0;
		bool quit = false;
		bool pause = false;     // pause/continue requested
		bool restart = false;
	};
	Input input_state;
	bool game_running = false;
	unsigned best_score = 0;

	// Writes a line of text straight onto the display (the game owns the screen)
	class VisibleLine : public OutStream {
	public:
		VisibleLine(unsigned row, uint8_t attr, unsigned column = 0) : row(row), column(column), attr(attr) {}

		// Continue at `new_column`, blanking the gap up to it
		void at(unsigned new_column) {
			flush();
			while (column < new_column) {
				Cga::putVisible(column++, row, ' ', attr);
			}
			column = new_column;
		}

		// Blank the rest of the row
		void finish() {
			flush();
			while (column < Cga::COLUMNS) {
				Cga::putVisible(column++, row, ' ', attr);
			}
		}

	protected:
		void emit(const char* str, size_t length) override {
			for (size_t i = 0; i < length; ++i) {
				Cga::putVisible(column++, row, str[i], attr);
			}
		}

	private:
		unsigned row;
		unsigned column = 0;
		uint8_t attr;
	};

	class SnakeGame : public Thread {
	public:
		SnakeGame() : Thread("snake") {}

		void action() override {
			random_state = readTimestamp() | 1;
			{
				GuardedSection section;
				Cga::capture();
				newGame();
			}
			for (;;) {
				Bellringer::sleep(tickMilliseconds());
				GuardedSection section;
				Input& input = input_state;
				if (input.quit) {
					break;
				}
				if (game_over) {
					if (input.restart) {
						newGame();
					}
				} else {
					if (input.pause) {
						input.pause = false;
						paused = !paused;
					}
					if (!paused) {
						step();
					}
					drawStatus();
				}
			}
			GuardedSection section;
			Cga::release();
			game_running = false;
		}

	private:
		Pixel field[HEIGHT][WIDTH];
		Point body[WIDTH * HEIGHT];   // ring buffer: body[tail_index] is the tail
		unsigned tail_index = 0;
		unsigned length = 0;
		Direction direction = Direction::RIGHT;
		unsigned growth = 0;          // steps in which the tail stays where it is
		unsigned score = 0;
		bool paused = false;
		bool game_over = false;
		uint64_t random_state = 1;

		static uint64_t readTimestamp() {
			uint32_t low, high;
			asm volatile("rdtsc" : "=a"(low), "=d"(high));
			return (static_cast<uint64_t>(high) << 32) | low;
		}

		uint64_t random() {
			random_state ^= random_state << 13;
			random_state ^= random_state >> 7;
			random_state ^= random_state << 17;
			return random_state;
		}

		unsigned tickMilliseconds() const {
			unsigned faster = score * 2;
			return faster < SLOWEST_TICK_MS - FASTEST_TICK_MS ? SLOWEST_TICK_MS - faster : FASTEST_TICK_MS;
		}

		Point& head() { return body[(tail_index + length - 1) % (WIDTH * HEIGHT)]; }

		void set(Point point, Pixel pixel) {
			field[point.y][point.x] = pixel;
			drawCell(point.x, point.y / 2);
		}

		// One text cell shows two pixels: the upper one as the foreground of an upper half
		// block, the lower one as the background (or the other way round, because only
		// the foreground can use the bright colors).
		void drawCell(unsigned x, unsigned cell_row) {
			Cga::Color top = PIXEL_COLORS[field[cell_row * 2][x]];
			Cga::Color bottom = PIXEL_COLORS[field[cell_row * 2 + 1][x]];
			char character;
			uint8_t attr;
			if (top == bottom) {
				character = top == Cga::BLACK ? ' ' : Cga::FULL_BLOCK;
				attr = Cga::attribute(top);
			} else if (bottom < Cga::DARK_GREY || top >= Cga::DARK_GREY) {
				character = Cga::UPPER_HALF_BLOCK;   // (two bright colors: bottom shown darker)
				attr = Cga::attribute(top, bottom);
			} else {
				character = Cga::LOWER_HALF_BLOCK;
				attr = Cga::attribute(bottom, top);
			}
			Cga::putVisible(x, cell_row + 1, character, attr);
		}

		void newGame() {
			input_state = Input{};
			for (unsigned y = 0; y < HEIGHT; ++y) {
				for (unsigned x = 0; x < WIDTH; ++x) {
					bool border = x == 0 || y == 0 || x == WIDTH - 1 || y == HEIGHT - 1;
					field[y][x] = border ? WALL : EMPTY;
				}
			}
			tail_index = 0;
			length = 0;
			for (unsigned i = 0; i < START_LENGTH; ++i) {
				body[length++] = Point{static_cast<uint8_t>(WIDTH / 2 - START_LENGTH + i), HEIGHT / 2};
				field[HEIGHT / 2][WIDTH / 2 - START_LENGTH + i] = BODY;
			}
			field[head().y][head().x] = HEAD;
			direction = Direction::RIGHT;
			growth = 0;
			score = 0;
			paused = false;
			game_over = false;
			placeFood();

			for (unsigned row = 0; row < HEIGHT / 2; ++row) {
				for (unsigned x = 0; x < WIDTH; ++x) {
					drawCell(x, row);
				}
			}
			drawStatus();
		}

		void placeFood() {
			for (unsigned attempt = 0; attempt < 100000; ++attempt) {
				Point point{static_cast<uint8_t>(1 + random() % (WIDTH - 2)),
				            static_cast<uint8_t>(1 + random() % (HEIGHT - 2))};
				if (field[point.y][point.x] == EMPTY) {
					set(point, FOOD);
					return;
				}
			}
			endGame();   // no room left: that counts as winning
		}

		// Take the next queued turn that makes sense (no reversal into the own body)
		void turn() {
			Input& input = input_state;
			while (input.turn_count > 0) {
				Direction wanted = input.turns[0];
				input.turns[0] = input.turns[1];
				--input.turn_count;
				if (wanted != direction && !opposite(wanted, direction)) {
					direction = wanted;
					return;
				}
			}
		}

		void step() {
			turn();
			Point next = head();
			switch (direction) {
				case Direction::UP: --next.y; break;
				case Direction::DOWN: ++next.y; break;
				case Direction::LEFT: --next.x; break;
				case Direction::RIGHT: ++next.x; break;
			}

			// The tail moves on first, so the head may take its place
			if (growth > 0) {
				--growth;
			} else {
				set(body[tail_index], EMPTY);
				tail_index = (tail_index + 1) % (WIDTH * HEIGHT);
				--length;
			}

			Pixel target = field[next.y][next.x];
			if (target == WALL || target == BODY) {
				endGame();
				return;
			}
			set(head(), BODY);
			body[(tail_index + length) % (WIDTH * HEIGHT)] = next;
			++length;
			set(next, HEAD);

			if (target == FOOD) {
				++score;
				growth += GROWTH_PER_FOOD;
				placeFood();
			}
		}

		void endGame() {
			game_over = true;
			if (score > best_score) {
				best_score = score;
			}
			drawStatus();
			constexpr char TEXT[] = "  GAME OVER - Enter: new game, Esc: quit  ";
			VisibleLine message(Cga::ROWS / 2, Cga::attribute(Cga::WHITE, Cga::RED), (Cga::COLUMNS - sizeof(TEXT) + 1) / 2);
			message << TEXT;
			message.flush();
		}

		void drawStatus() {
			VisibleLine line(0, Cga::attribute(Cga::BLACK, Cga::LIGHT_GREY));
			line << dec << " SNAKE   score " << score << "   best " << best_score << "   running on CPU " << Core::id();
			line.at(50);
			if (game_over) {
				line << "game over";
			} else if (paused) {
				line << "PAUSED - P: continue";
			} else {
				line << "arrows/WASD  P  Esc";
			}
			line.finish();
		}
	};
}  // namespace

void Snake::start() {
	kassert(Guard::active());
	if (game_running) {
		return;
	}
	game_running = true;
	Scheduler::spawn(new SnakeGame());
}

bool Snake::running() { return game_running; }

void Snake::input(const Key& key) {
	Input& input = input_state;
	auto steer = [&input](Direction direction) {
		if (input.turn_count < 2) {
			input.turns[input.turn_count++] = direction;
		}
	};
	switch (key.special) {
		case Key::UP: steer(Direction::UP); return;
		case Key::DOWN: steer(Direction::DOWN); return;
		case Key::LEFT: steer(Direction::LEFT); return;
		case Key::RIGHT: steer(Direction::RIGHT); return;
		case Key::ESCAPE: input.quit = true; return;
		case Key::ENTER: input.restart = true; return;
		default: break;
	}
	switch (key.character) {
		case 'w': case 'W': steer(Direction::UP); return;
		case 's': case 'S': steer(Direction::DOWN); return;
		case 'a': case 'A': steer(Direction::LEFT); return;
		case 'd': case 'D': steer(Direction::RIGHT); return;
		case 'p': case 'P': input.pause = true; return;
		default: return;
	}
}
