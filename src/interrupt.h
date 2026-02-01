#ifndef INTERRUPT_H
#define INTERRUPT_H

#include "mmu.h"

enum InterruptFlags {
	VBLANK = (1 << 0),
	LCD_STAT = (1 << 1),
	TIMER = (1 << 2),
	SERIAL = (1 << 3),
	JOYPAD = (1 << 4)
};

enum InterruptHandlers {
	VBLANK_HANDLER = 0x40,
	LCD_STAT_HANDLER = 0x48,
	TIMER_HANDLER = 0x50,
	SERIAL_HANDLER = 0x58,
	JOYPAD_HANDLER = 0x60
};

static inline void interrupt_set_flag(Mmu *mmu, int flag) {
	mmu_write_byte(mmu, 0xFF0F, mmu_read_byte(mmu, 0xFF0F) | flag);
}

static inline uint8_t interrupt_get_flag(Mmu *mmu, int flag) {
	return (mmu_read_byte(mmu, 0xFF0F) & flag) ? 1 : 0;
}

#endif
