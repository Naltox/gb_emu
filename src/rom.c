#include "rom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void rom_init(Cartridge *cartridge) {
	cartridge->mmu = NULL;
	cartridge->data = NULL;
	cartridge->title = NULL;
}

void rom_load(Cartridge *cartridge, const char *path) {
	FILE *file = fopen(path, "rb");
	if (file == NULL) {
		printf("Failed to open ROM file %s\n", path);
		return;
	}

	fseek(file, 0, SEEK_END);
	long file_size = ftell(file);
	fseek(file, 0, SEEK_SET);

	cartridge->data = (uint8_t *)malloc(file_size);
	fread(cartridge->data, 1, file_size, file);
	fclose(file);

	cartridge->title = (char *)malloc(17);
	snprintf(cartridge->title, 17, "%s", (char *)(cartridge->data + 0x134));
	cartridge->title[16] = '\0';
}

uint8_t rom_io_read_fn(void *udata, uint16_t address) {
	Cartridge *cartridge = udata;

	// Empty ROM returns 0xFF so we can see nice black Nintendo logo
	if (cartridge->data == NULL) {
		return 0xFF;
	}

	return cartridge->data[address];
}

void rom_io_write_fn(void *udata, uint16_t address, uint8_t value) {
	
}

void rom_bind_to_bus(Cartridge *cartridge, Mmu *mmu) {
	cartridge->mmu = mmu;

	mmu_register_io(mmu, (IoDevice){
		.start = 0x0000,
		.end = 0x7FFF,
		.read = rom_io_read_fn,
		.write = rom_io_write_fn,
		.udata = cartridge,
	});
}
