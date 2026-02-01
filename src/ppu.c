#include "ppu.h"
#include "mmu.h"
#include "interrupt.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Game Boy color palette in RGBA8888 (0xRRGGBBAA) for direct use with SDL texture
static const uint32_t COLORS[4] = {
	0xE0F8D0FF, // Color 0 (lightest)
	0x88C070FF, // Color 1
	0x346856FF, // Color 2
	0x081820FF	// Color 3 (darkest)
};
 

void ppu_init(Ppu *ppu) {
	ppu->mode = MODE_HBLANK;
	ppu->scanline = 0;
	ppu->lyc = 0;
	ppu->lcd_control_raw = 0;
	ppu->lcd_status_raw = 0;
	ppu->bg_scroll_x = 0;
	ppu->bg_scroll_y = 0;
	ppu->window_scroll_x = 0;
	ppu->window_scroll_y = 0;
	ppu->cycles = 0;
	memset(ppu->framebuffer, 0, sizeof(ppu->framebuffer));
}

void compare_lyc(Ppu *ppu) {
	ppu->lcd_status.lyc_ly_equal = ppu->scanline == ppu->lyc;
	if (ppu->lcd_status.lyc_ly_equal) {
		interrupt_set_flag(ppu->mmu, LCD_STAT);
	}
}

void render_background_line(Ppu *ppu) {
	if (!ppu->lcd_control.lcd_enable || !ppu->lcd_control.bg_windows_display) {
		return;
	}

	// Select tilemap based on bg_tile_map bit (0 = 0x9800, 1 = 0x9C00)
	uint8_t *memory = mmu_get_memory(ppu->mmu);
	uint8_t *tilemap = memory + (ppu->lcd_control.bg_tile_map ? 0x9C00 : 0x9800);

	uint8_t bg_pallete = memory[0xFF47];

	for (int x = 0; x < 160; x++) {
		// Add scroll offsets to get tilemap coordinates
		uint8_t tile_map_x = (x + ppu->bg_scroll_x) % 256;
		uint8_t tile_map_y = (ppu->scanline + ppu->bg_scroll_y) % 256;

		// Calculate which tile in the tilemap (32x32 tiles)
		uint8_t tile_col = (tile_map_x / 8) % 32;
		uint8_t tile_row = (tile_map_y / 8) % 32;

		// Look up tile index from tilemap
		// NOTE: tilemap has 1024 entries; index must not overflow 8-bit.
		uint16_t tile_map_index = (uint16_t)tile_row * 32u + (uint16_t)tile_col;
		uint8_t tile_index_raw = *(tilemap + tile_map_index);

		// Calculate tile address based on addressing mode
		uint8_t *tile;
		// tile = memory + 0x8000 + (tile_index_raw * 16);

		if (ppu->lcd_control.bg_window_data_select) {
			// Unsigned addressing: tile_index is 0-255, tiles at 0x8000-0x8FFF
			tile = memory + 0x8000 + (tile_index_raw * 16);
		} else {
			// The “$8800 method” uses $9000 as its base pointer and uses a signed addressing,
			// meaning that tiles 0-127 are in block 2, and tiles -128 to -1 are in block 1; or, to
			// put it differently, “$8800 addressing” takes tiles 0-127 from block 2 and tiles
			// 128-255 from block 1.
			int8_t tile_index_signed = (int8_t)tile_index_raw;
			uint16_t tile_addr = 0x9000 + (int16_t)(tile_index_signed * 16);
			tile = memory + tile_addr;
		}

		uint8_t tile_row_in_tile = tile_map_y % 8;
		uint8_t tile_col_in_tile = tile_map_x % 8;

		uint8_t low_byte = *(tile + tile_row_in_tile * 2);
		uint8_t high_byte = *(tile + tile_row_in_tile * 2 + 1);

		uint8_t colorIndex = ((high_byte >> (7 - tile_col_in_tile)) & 1) << 1 |
							 ((low_byte >> (7 - tile_col_in_tile)) & 1);

		uint32_t color = COLORS[(bg_pallete >> (colorIndex * 2)) & 0x3];

		ppu->framebuffer[ppu->scanline * 160 + x] = color;
	}
}

void render_window_line(Ppu *ppu) {
	// TODO: Implement window rendering
	if (!ppu->lcd_control.window_enable) {
		return;
	}

	if (ppu->scanline < ppu->window_scroll_y) {
		return;
	}
}

void render_objects_line(Ppu *ppu) {
	if (!ppu->lcd_control.obj_enable) {
		return;
	}

	uint8_t *memory = mmu_get_memory(ppu->mmu);
	uint8_t *oam = memory + 0xFE00;
	uint8_t *tiles = memory + 0x8000;

	uint8_t rendered_objects = 0;

	uint8_t pallete0 = memory[0xFF48];
	uint8_t pallete1 = memory[0xFF49];

	for (int i = 0; i < 40; i++) {
		if (rendered_objects >= 10) {
			break;
		}

		int16_t y = oam[i * 4];

		y -= 16;

		// Object is off the screen
		if (y >= 144) {
			continue;
		}

		// Object is below the current scanline
		if (y > ppu->scanline) {
			continue;
		}

		// Object is 8*8 and under the top of the screen
		if (y < 0 && ppu->lcd_control.obj_size == 0) {
			continue;
		}

		// Object is 16*16 and under the top of the screen
		if (y < -8 && ppu->lcd_control.obj_size == 1) {
			continue;
		}

		if (ppu->scanline - y >= 8 && ppu->lcd_control.obj_size == 0) {
			continue;
		}

		if (ppu->scanline - y >= 16 && ppu->lcd_control.obj_size == 1) {
			continue;
		}

		// X coordinate does not affect
		uint8_t x = oam[i * 4 + 1];
		x -= 8;

		uint8_t tile_index = oam[i * 4 + 2];
		uint8_t attributes = oam[i * 4 + 3];

		uint8_t pallete = (attributes & 0x10) ? pallete1 : pallete0; 
		// TODO: Implement bank selection, X flip, Y flip, priority
		
		uint8_t y_in_tile = ppu->scanline - y;

		if (ppu->lcd_control.obj_size == 0) {
			uint8_t *tile = tiles + (tile_index * 16);

			uint8_t low_byte = *(tile + y_in_tile * 2);
			uint8_t high_byte = *(tile + y_in_tile * 2 + 1);
 
			for (int i = 0; i < 8; i++) {
				uint8_t color_index = ((high_byte >> (7 - i)) & 1) << 1 | ((low_byte >> (7 - i)) & 1);
				uint32_t px = COLORS[(pallete >> (color_index * 2)) & 0x3];
				if (color_index != 0) {
					ppu->framebuffer[(ppu->scanline) * 160 + x + i] = px;
				}
			} 
		} else {
			// TODO: Implement 16*16 object rendering
		}
		
		rendered_objects++;
	}
}

void render_line(Ppu *ppu) {
	render_background_line(ppu);
	render_window_line(ppu);
	render_objects_line(ppu);
}

void ppu_tick(Ppu *ppu, int t_ticks) {
	ppu->cycles += t_ticks;

	ppu->can_render = false;

	// When LCD is disabled, PPU is effectively off; LY resets to 0 and screen is blank.
	if (!ppu->lcd_control.lcd_enable) {
		ppu->cycles = 0;
		ppu->scanline = 0;
		ppu->mode = MODE_HBLANK;
		ppu->can_render = false;
		return;
	}

	if (ppu->mode == MODE_HBLANK) {
		if (ppu->cycles >= 204) {
			ppu->cycles -= 204;
			ppu->scanline++;
			compare_lyc(ppu);

			if (ppu->scanline == 144) {
				ppu->mode = MODE_VBLANK;
				interrupt_set_flag(ppu->mmu, VBLANK);
				if (ppu->lcd_status.vblank_interrupt) {
					interrupt_set_flag(ppu->mmu, LCD_STAT);
				}
				ppu->can_render = true;
				return;
			} else {
				ppu->mode = MODE_OAM;
				if (ppu->lcd_status.oam_interrupt) {
					interrupt_set_flag(ppu->mmu, LCD_STAT);
				}
			}
		}

	} else if (ppu->mode == MODE_VBLANK) {
		if (ppu->cycles >= 456) {
			ppu->cycles -= 456;
			ppu->scanline++;
			if (ppu->scanline == 153) {
				ppu->mode = MODE_OAM;
				ppu->scanline = 0;
				if (ppu->lcd_status.oam_interrupt) {
					interrupt_set_flag(ppu->mmu, LCD_STAT);
				}
			}
		}

	} else if (ppu->mode == MODE_OAM) {
		if (ppu->cycles >= 80) {
			ppu->cycles -= 80;
			ppu->mode = MODE_DRAW;
		}

	} else if (ppu->mode == MODE_DRAW) {
		if (ppu->cycles >= 172) {
			ppu->cycles -= 172;

			render_line(ppu);

			ppu->mode = MODE_HBLANK;
			if (ppu->lcd_status.hblank_interrupt) {
				interrupt_set_flag(ppu->mmu, LCD_STAT);
			}
		}
	}
}

uint8_t ppu_io_read_fn(void *udata, uint16_t address) {
	Ppu *ppu = udata;
	// 0xFF40 - LCDC: LCD Control
	if (address == 0xFF40) {
		return ppu->lcd_control_raw;
	}

	// 0xFF41 - LCD Status
	if (address == 0xFF41) {
		return ppu->lcd_status_raw;
	}

	// 0xFF42 - SCY: Scroll Y
	if (address == 0xFF42) {
		return ppu->bg_scroll_y;
	}

	// 0xFF43 - SCX: Scroll X
	if (address == 0xFF43) {
		return ppu->bg_scroll_x;
	}

	// 0xFF44 - LY: LCD Y-coordinate
	if (address == 0xFF44) {
		return ppu->scanline;
	}

	// 0xFF45 - LYC: LCD Y-coordinate Compare
	if (address == 0xFF45) {
		return ppu->lyc;
	}

	assert(0);
	return 0xFF;
}

void ppu_io_write_fn(void *udata, uint16_t address, uint8_t value) {
	Ppu *ppu = udata;

	// 0xFF40 - LCDC: LCD Control
	if (address == 0xFF40) {
		ppu->lcd_control_raw = value;
		return;
	}

	// 0xFF41 - LCD Status
	if (address == 0xFF41) {
		ppu->lcd_status_raw = value;
		return;
	}

	// 0xFF42 - SCY: Scroll Y
	if (address == 0xFF42) {
		ppu->bg_scroll_y = value;
		return;
	}

	// 0xFF43 - SCX: Scroll X
	if (address == 0xFF43) {
		ppu->bg_scroll_x = value;
		return;
	}

	// 0xFF44 - LY: LCD Y-coordinate
	if (address == 0xFF44) {
		// LY is read-only
		return;
	}
}

void ppu_bind_to_bus(Ppu *ppu, Mmu *mmu) {
	ppu->mmu = mmu;
	mmu_register_io(mmu, (IoDevice){
		.start = 0xFF40,
		.end = 0xFF45,
		.read = ppu_io_read_fn,
		.write = ppu_io_write_fn,
		.udata = ppu,
	});
}