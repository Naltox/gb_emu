#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include "mmu.h"

typedef struct Timer {
	int tick_tima;
	uint8_t tima;
	uint16_t div;
	uint8_t tma;
	uint8_t tac;

	Mmu *mmu;
} Timer;

void timer_init(Timer *timer);

void timer_tick(Timer *timer, int last_cycles);

void timer_bind_to_bus(Timer *timer, Mmu *mmu);

#endif