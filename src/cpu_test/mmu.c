#include "../mmu.h"
#include <string.h>
 

void mmu_init(Mmu *mmu) {
	memset(mmu->memory, 0, sizeof(mmu->memory));
	mmu->io_index = 0;
	memset(mmu->mmap, 0, sizeof(mmu->mmap));
	mmu->bootrom = NULL;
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
	return mmu->memory[address];
}

uint16_t mmu_read_short(Mmu *mmu, uint16_t address) {
	return (mmu_read_byte(mmu, address + 1) << 8) | mmu_read_byte(mmu, address);
}

void mmu_write_byte(Mmu *mmu, uint16_t address, uint8_t value) {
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