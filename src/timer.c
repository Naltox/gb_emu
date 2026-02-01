#include "timer.h"
#include "interrupt.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void timer_init(Timer *timer) {
	timer->tick_tima = 0;
	timer->div = 0;
	timer->tima = 0;
	timer->tma = 0;
	timer->tac = 0;
	timer->mmu = NULL;
}

const int tima_thresholds[] = {
	1024, // 256 M-cycles, 1024 T-cycles
	16, // 4 M-cycles, 16 T-cycles
	64, // 16 M-cycles, 64 T-cycles
	256 // 64 M-cycles, 256 T-cycles
};

void timer_tick(Timer *timer, int last_cycles) {
	timer->div += last_cycles;
 
	if (!(timer->tac & 0x04)) {
		return;
	}

	timer->tick_tima += last_cycles;
	
	int ticks_threshold = tima_thresholds[timer->tac & 0x03];
	while (timer->tick_tima >= ticks_threshold) {
		timer->tick_tima -= ticks_threshold;

		timer->tima++;

		if (timer->tima == 0) {
			timer->tima = timer->tma;

			interrupt_set_flag(timer->mmu, TIMER);
		}
	}
}

uint8_t timer_io_read_fn(void *udata, uint16_t address) {
	Timer *timer = udata;

	// 0xFF04 - DIV: Divider register
	if (address == 0xFF04) {
		return (uint8_t)(timer->div >> 8);
	}

	// 0xFF05 - TIMA: Timer counter
	if (address == 0xFF05) {
		return timer->tima;
	}

	// 0xFF06 - TMA: Timer modulo
	if (address == 0xFF06) {
		return timer->tma;
	}

	// 0xFF07 - TAC: Timer control
	if (address == 0xFF07) {
		return timer->tac;
	}

	assert(0);
	return 0xFF;
}

void timer_io_write_fn(void *udata, uint16_t address, uint8_t value) {
	Timer *timer = udata;

	// 0xFF04 - DIV: Divider register
	if (address == 0xFF04) {
		timer->div = 0;
		return;
	}

	// 0xFF05 - TIMA: Timer counter
	if (address == 0xFF05) {
		timer->tima = value;
		timer->tick_tima = 0;
		return;
	}

	// 0xFF06 - TMA: Timer modulo
	if (address == 0xFF06) {
		timer->tma = value;
		return;
	}

	// 0xFF07 - TAC: Timer control
	if (address == 0xFF07) {
		timer->tac = value;
		return;
	}
}

void timer_bind_to_bus(Timer *timer, Mmu *mmu) {
	timer->mmu = mmu;

	mmu_register_io(mmu, (IoDevice){
		.start = 0xFF04,
		.end = 0xFF07,
		.read = timer_io_read_fn,
		.write = timer_io_write_fn,
		.udata = timer,
	});
}