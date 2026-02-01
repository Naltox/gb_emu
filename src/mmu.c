#include "mmu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void mmu_init(Mmu *mmu) {
	mmu->bootrom = NULL;
	memset(mmu->memory, 0, sizeof(mmu->memory));
	mmu->io_index = 0;
	memset(mmu->mmap, 0, sizeof(mmu->mmap));
}

void mmu_register_io(Mmu *mmu, IoDevice range) {
	mmu->io[mmu->io_index++] = range;

	for (int i = range.start; i <= range.end; i++) {
		mmu->mmap[i].read = range.read;
		mmu->mmap[i].write = range.write;
		mmu->mmap[i].udata = range.udata;
	}
}

uint8_t mmu_read_byte(Mmu *mmu, uint16_t address) {

	if (address < 0x0100 && mmu->memory[0xFF50] == 0 && mmu->bootrom != NULL) {
		return mmu->bootrom[address];
	}

	// MMAP IO
	if (mmu->mmap[address].read != NULL) {
		return mmu->mmap[address].read(mmu->mmap[address].udata, address);
	}

	return mmu->memory[address];
}

uint16_t mmu_read_short(Mmu *mmu, uint16_t address) {
	return (mmu_read_byte(mmu, address + 1) << 8) | mmu_read_byte(mmu, address);
}

void mmu_write_byte(Mmu *mmu, uint16_t address, uint8_t value) {
	// MMAP IO
	if (mmu->mmap[address].write != NULL) {
		mmu->mmap[address].write(mmu->mmap[address].udata, address, value);
		return;
	}

	// 0xFF46 - OAM DMA: copy 160 bytes from (value * 0x100) to 0xFE00
	if (address == 0xFF46) {
		mmu->memory[0xFF46] = value;
		uint16_t src = (uint16_t)value << 8;
		for (unsigned i = 0; i < 160; i++) {
			mmu->memory[0xFE00 + i] = mmu_read_byte(mmu, src + i);
		}
		return;
	}

	mmu->memory[address] = value;
}

void mmu_write_short(Mmu *mmu, uint16_t address, uint16_t value) {
	mmu_write_byte(mmu, address, value & 0xFF);
	mmu_write_byte(mmu, address + 1, (value >> 8) & 0xFF);
}

uint8_t *mmu_get_memory(Mmu *mmu) {
	return mmu->memory;
}

void mmu_set_bootrom(Mmu *mmu, uint8_t *bootrom) {
	mmu->bootrom = bootrom;
}
