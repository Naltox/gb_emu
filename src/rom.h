#ifndef ROM_H
#define ROM_H

#include "mmu.h"
#include <stdint.h>


typedef struct Cartridge {
	Mmu *mmu;

	char* title;
	uint8_t *data;
} Cartridge;

void rom_init(Cartridge *cartridge);

void rom_load(Cartridge *cartridge, const char *path);

void rom_bind_to_bus(Cartridge *cartridge, Mmu *mmu);

#endif