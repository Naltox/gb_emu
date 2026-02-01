#ifndef JOYPAD_H
#define JOYPAD_H

#include "mmu.h"
#include <stdbool.h>
#include <stdint.h>

enum JoypadButtons {
	JOYPAD_DOWN = 1 << 3,
	JOYPAD_UP = 1 << 2,
	JOYPAD_LEFT = 1 << 1,
	JOYPAD_RIGHT = 1 << 0,

	JOYPAD_START = 1 << 7,
	JOYPAD_SELECT = 1 << 6,
	JOYPAD_B = 1 << 5,
	JOYPAD_A = 1 << 4,
};

typedef struct Joypad {
	uint8_t buttons_state;
	bool select_buttons;
	bool select_dpad;

	Mmu *mmu;
} Joypad;

void joypad_init(Joypad *joypad);

void joypad_press(Joypad *joypad, uint8_t key);

void joypad_release(Joypad *joypad, uint8_t key);

void joypad_bind_to_bus(Joypad *joypad, Mmu *mmu);

#endif