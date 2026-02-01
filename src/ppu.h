#ifndef PPU_H
#define PPU_H

#include "cpu.h"
#include "mmu.h"
#include <stdint.h>

enum PpuMode {
	MODE_HBLANK = 0,
	MODE_VBLANK = 1,
	MODE_OAM = 2,
	MODE_DRAW = 3
};

typedef struct Ppu {
	int cycles;
	Mmu *mmu;
	int mode;
	uint8_t scanline;
	uint8_t lyc;

	uint8_t bg_scroll_x;
	uint8_t bg_scroll_y;

	uint8_t window_scroll_x;
	uint8_t window_scroll_y;

	union {
		struct {
			uint8_t bg_windows_display : 1;
			uint8_t obj_enable : 1;
			uint8_t obj_size : 1; // True means 8x16 tiles
			uint8_t bg_tile_map : 1;
			uint8_t bg_window_data_select : 1;
			uint8_t window_enable : 1;
			uint8_t window_display_select : 1;
			uint8_t lcd_enable : 1;
		} lcd_control;
		uint8_t lcd_control_raw;
	};

	union {
		struct {
			uint8_t ppu_mode : 2;
			uint8_t lyc_ly_equal : 1;
			uint8_t hblank_interrupt : 1;
			uint8_t vblank_interrupt : 1;
			uint8_t oam_interrupt : 1;
			uint8_t lyc_interrupt : 1;
		} lcd_status;
		uint8_t lcd_status_raw;
	};

	uint32_t framebuffer[160 * 144];
	bool can_render;

} Ppu;

void ppu_init(Ppu *ppu);
void ppu_tick(Ppu *ppu, int t_ticks);
void ppu_bind_to_bus(Ppu *ppu, Mmu *mmu);

#endif