#ifndef CPU_H
#define CPU_H

#include "mmu.h"
#include <stdbool.h>
#include <stdint.h>

static const uint8_t ticks[] = {
	4,	12, 8,	8, 4, 4,  8,  4,  20, 8,  8, 8,	 4, 4,	8,	4,	4,	12, 8, 8,  4, 4,  8, 4,	 12, 8,
	8,	8,	4,	4, 8, 4,  0,  12, 8,  8,  4, 4,	 8, 4,	0,	8,	8,	8,	4, 4,  8, 4,  0, 12, 8,	 8,
	12, 12, 12, 4, 0, 8,  8,  8,  4,  4,  8, 4,	 4, 4,	4,	4,	4,	4,	8, 4,  4, 4,  4, 4,	 4,	 4,
	8,	4,	4,	4, 4, 4,  4,  4,  8,  4,  4, 4,	 4, 4,	4,	4,	8,	4,	4, 4,  4, 4,  4, 4,	 8,	 4,
	4,	4,	4,	4, 4, 4,  8,  4,  8,  8,  8, 8,	 8, 8,	4,	8,	4,	4,	4, 4,  4, 4,  8, 4,	 4,	 4,
	4,	4,	4,	4, 8, 4,  4,  4,  4,  4,  4, 4,	 8, 4,	4,	4,	4,	4,	4, 4,  8, 4,  4, 4,	 4,	 4,
	4,	4,	8,	4, 4, 4,  4,  4,  4,  4,  8, 4,	 4, 4,	4,	4,	4,	4,	8, 4,  4, 4,  4, 4,	 4,	 4,
	8,	4,	4,	4, 4, 4,  4,  4,  8,  4,  0, 12, 0, 16, 0,	16, 8,	16, 0, 16, 0, 4,  0, 24, 8,	 16,
	0,	12, 0,	4, 0, 16, 8,  16, 0,  16, 0, 4,	 0, 4,	8,	16, 12, 12, 8, 4,  4, 16, 8, 16, 16, 4,
	16, 4,	4,	4, 8, 16, 12, 12, 8,  4,  4, 16, 8, 16, 12, 8,	16, 4,	4, 4,  8, 16,
};

static const uint8_t ticks_prefixed[] = {
	8,	8, 8,  8, 8,  8, 16, 8, 8,	8, 8,  8, 8,  8, 16, 8, 8,	8, 8,  8, 8,  8, 16, 8, 8,	8,
	8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8, 8,	 8, 8,	8,
	8,	8, 16, 8, 8,  8, 8,	 8, 8,	8, 16, 8, 8,  8, 8,	 8, 8,	8, 12, 8, 8,  8, 8,	 8, 8,	8,
	12, 8, 8,  8, 8,  8, 8,	 8, 12, 8, 8,  8, 8,  8, 8,	 8, 12, 8, 8,  8, 8,  8, 8,	 8, 12, 8,
	8,	8, 8,  8, 8,  8, 12, 8, 8,	8, 8,  8, 8,  8, 12, 8, 8,	8, 8,  8, 8,  8, 12, 8, 8,	8,
	8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8, 8,	 8, 8,	8,
	8,	8, 16, 8, 8,  8, 8,	 8, 8,	8, 16, 8, 8,  8, 8,	 8, 8,	8, 16, 8, 8,  8, 8,	 8, 8,	8,
	16, 8, 8,  8, 8,  8, 8,	 8, 16, 8, 8,  8, 8,  8, 8,	 8, 16, 8, 8,  8, 8,  8, 8,	 8, 16, 8,
	8,	8, 8,  8, 8,  8, 16, 8, 8,	8, 8,  8, 8,  8, 16, 8, 8,	8, 8,  8, 8,  8, 16, 8, 8,	8,
	8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8, 8,	 8, 8,	8, 8,  8, 16, 8,
};

typedef struct Cpu {
	union {
		struct {
			uint8_t F;
			uint8_t A;
		};
		uint16_t AF;
	};

	union {
		struct {
			uint8_t C;
			uint8_t B;
		};
		uint16_t BC;
	};

	union {
		struct {
			uint8_t E;
			uint8_t D;
		};
		uint16_t DE;
	};

	union {
		struct {
			uint8_t L;
			uint8_t H;
		};
		uint16_t HL;
	};

	uint16_t SP;
	uint16_t PC;

	bool IME; // Interrupt Master Enable

	Mmu *mmu;

	// last OP T-cycles
	int last_cycles;

	bool halt;
} Cpu;

enum Flags {
	FLAG_ZERO = (1 << 7),
	FLAG_SUBTRACT = (1 << 6),
	FLAG_HALF_CARRY = (1 << 5),
	FLAG_CARRY = (1 << 4)
};

void cpu_init(Cpu *cpu);

void cpu_bind_to_bus(Cpu *cpu, Mmu *mmu);

void cpu_reset(Cpu *cpu);

void cpu_step(Cpu *cpu);

uint8_t cpu_get_flag(Cpu *cpu, int flag);

void cpu_set_flag(Cpu *cpu, int flag, uint8_t value);

void cpu_print_state(Cpu *cpu);

void cpu_execute_opcode(Cpu *cpu, uint8_t opcode);

bool cpu_handle_interrupts(Cpu *cpu);

#endif