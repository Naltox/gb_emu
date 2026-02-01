#ifndef MMU_H
#define MMU_H
#include <stdint.h>

typedef uint8_t (*io_read_fn)(void *udata, uint16_t addr);
typedef void (*io_write_fn)(void *udata, uint16_t addr, uint8_t val);

typedef struct IoDevice {
	uint16_t start;
	uint16_t end;
	io_read_fn read;
	io_write_fn write;
	void *udata; // usually a pointer to the device itself
} IoDevice;

typedef struct MmapEntry {
	io_read_fn read;
	io_write_fn write;
	void *udata;
} MmapEntry;

typedef struct Mmu {

	uint8_t* bootrom;		

	int io_index;
	IoDevice io[10];

	uint8_t memory[0x10000];
	MmapEntry mmap[0x10000];
} Mmu;

void mmu_register_io(Mmu *mmu, IoDevice range);

void mmu_init(Mmu *mmu); 

uint8_t mmu_read_byte(Mmu *mmu, uint16_t address);

uint16_t mmu_read_short(Mmu *mmu, uint16_t address);

void mmu_write_byte(Mmu *mmu, uint16_t address, uint8_t value);

void mmu_write_short(Mmu *mmu, uint16_t address, uint16_t value);

uint8_t *mmu_get_memory(Mmu *mmu);

void mmu_set_bootrom(Mmu *mmu, uint8_t *bootrom);

#endif