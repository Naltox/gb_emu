#include "cpu.h"
#include "interrupt.h"
#include <stdio.h>

static void print_bin8(uint8_t val, char *buf) {
	for (int i = 7; i >= 0; i--) {
		buf[7 - i] = (val & (1 << i)) ? '1' : '0';
	}
	buf[8] = '\0';
}

static void print_bin16(uint16_t val, char *buf) {
	for (int i = 15; i >= 0; i--) {
		buf[15 - i] = (val & (1 << i)) ? '1' : '0';
	}
	buf[16] = '\0';
}

void cpu_print_state(Cpu *cpu) {
	char bin8[9], bin16[17];

	printf("┌─────┬──────┬───────┬──────────────────┐\n");
	printf("│ Reg │  Hex │  Dec  │       Bin        │\n");
	printf("├─────┼──────┼───────┼──────────────────┤\n");

	print_bin8(cpu->A, bin8);
	printf("│  A  │  %02X  │  %3d  │         %s │\n", cpu->A, cpu->A, bin8);
	print_bin8(cpu->F, bin8);
	printf("│  F  │  %02X  │  %3d  │         %s │\n", cpu->F, cpu->F, bin8);
	print_bin16(cpu->AF, bin16);
	printf("│  AF │ %04X │ %5d │ %s │\n", cpu->AF, cpu->AF, bin16);
	printf("├─────┼──────┼───────┼──────────────────┤\n");

	print_bin8(cpu->B, bin8);
	printf("│  B  │  %02X  │  %3d  │         %s │\n", cpu->B, cpu->B, bin8);
	print_bin8(cpu->C, bin8);
	printf("│  C  │  %02X  │  %3d  │         %s │\n", cpu->C, cpu->C, bin8);
	print_bin16(cpu->BC, bin16);
	printf("│  BC │ %04X │ %5d │ %s │\n", cpu->BC, cpu->BC, bin16);
	printf("├─────┼──────┼───────┼──────────────────┤\n");

	print_bin8(cpu->D, bin8);
	printf("│  D  │  %02X  │  %3d  │         %s │\n", cpu->D, cpu->D, bin8);
	print_bin8(cpu->E, bin8);
	printf("│  E  │  %02X  │  %3d  │         %s │\n", cpu->E, cpu->E, bin8);
	print_bin16(cpu->DE, bin16);
	printf("│  DE │ %04X │ %5d │ %s │\n", cpu->DE, cpu->DE, bin16);
	printf("├─────┼──────┼───────┼──────────────────┤\n");

	print_bin8(cpu->H, bin8);
	printf("│  H  │  %02X  │  %3d  │         %s │\n", cpu->H, cpu->H, bin8);
	print_bin8(cpu->L, bin8);
	printf("│  L  │  %02X  │  %3d  │         %s │\n", cpu->L, cpu->L, bin8);
	print_bin16(cpu->HL, bin16);
	printf("│  HL │ %04X │ %5d │ %s │\n", cpu->HL, cpu->HL, bin16);
	printf("├─────┼──────┼───────┼──────────────────┤\n");

	print_bin16(cpu->SP, bin16);
	printf("│  SP │ %04X │ %5d │ %s │\n", cpu->SP, cpu->SP, bin16);
	print_bin16(cpu->PC, bin16);
	printf("│  PC │ %04X │ %5d │ %s │\n", cpu->PC, cpu->PC, bin16);
	printf("├─────┴──────┴───────┴──────────────────┤\n");
	printf("│ Flags: Z=%d  N=%d  H=%d  C=%d             │\n", (cpu->F & FLAG_ZERO) ? 1 : 0,
		   (cpu->F & FLAG_SUBTRACT) ? 1 : 0, (cpu->F & FLAG_HALF_CARRY) ? 1 : 0,
		   (cpu->F & FLAG_CARRY) ? 1 : 0);
	printf("└───────────────────────────────────────┘\n");
}

void cpu_init(Cpu *cpu) {
	cpu->AF = 0x0000;
	cpu->BC = 0x0000;
	cpu->DE = 0x0000;
	cpu->HL = 0x0000;
	cpu->SP = 0x0000;
	cpu->PC = 0x0000;
}
void cpu_bind_to_bus(Cpu *cpu, Mmu *mmu) {
	cpu->mmu = mmu;
}

void cpu_reset(Cpu *cpu) {
	cpu->AF = 0x0000;
	cpu->BC = 0x0000;
	cpu->DE = 0x0000;
	cpu->HL = 0x0000;
	cpu->SP = 0x0000;
	cpu->PC = 0x0000;
}

void cpu_set_flag(Cpu *cpu, int flag, uint8_t value) {
	if (value) {
		cpu->F |= flag;
	} else {
		cpu->F &= ~flag;
	}
}

uint8_t cpu_get_flag(Cpu *cpu, int flag) {
	return (cpu->F & flag) ? 1 : 0;
}

static inline void inc8(Cpu *cpu, uint8_t *dest) {
	cpu_set_flag(cpu, FLAG_HALF_CARRY, (*dest & 0x0F) == 0x0F);
	(*dest)++;
	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
}

static inline void inc16(Cpu *cpu, uint16_t *dest) {
	(*dest)++;
}

static inline void dec8(Cpu *cpu, uint8_t *dest) {
	cpu_set_flag(cpu, FLAG_HALF_CARRY, (*dest & 0x0F) == 0x00);
	(*dest)--;
	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, true);
}

static inline void dec16(Cpu *cpu, uint16_t *dest) {
	(*dest)--;
}

// LD r8, n8
static inline void ld_r8_n8(Cpu *cpu, uint8_t *reg) {
	*reg = mmu_read_byte(cpu->mmu, cpu->PC++);
}

// LD r16, n16
static inline void ld_r16_n16(Cpu *cpu, uint16_t *reg) {
	*reg = mmu_read_short(cpu->mmu, cpu->PC);
	cpu->PC += 2;
}

static inline void add_reg16_reg16(Cpu *cpu, uint16_t *reg1, uint16_t *reg2) {
	uint32_t result = (*reg1) + (*reg2);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, (((*reg1) & 0x0FFF) + (*reg2 & 0x0FFF) > 0x0FFF));
	cpu_set_flag(cpu, FLAG_CARRY, (result > 0xFFFF));

	*reg1 = (uint16_t)(result & 0xFFFF);
}

static inline void add_reg8_reg8(Cpu *cpu, uint8_t *reg1, uint8_t *reg2) {
	uint16_t result = (*reg1) + (*reg2);

	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_ZERO, ((uint8_t)result == 0));
	cpu_set_flag(cpu, FLAG_HALF_CARRY, (((*reg1) & 0x0F) + (*reg2 & 0x0F) > 0x0F));
	cpu_set_flag(cpu, FLAG_CARRY, (result > 0xFF));

	*reg1 = (uint8_t)(result & 0xFF);
}

static inline void add_reg16_e8(Cpu *cpu, uint16_t *reg, int8_t val) {
	uint16_t original = *reg;
	*reg = original + val;

	cpu_set_flag(cpu, FLAG_ZERO, false);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, ((original & 0x0F) + (val & 0x0F)) > 0x0F);
	cpu_set_flag(cpu, FLAG_CARRY, ((original & 0xFF) + (val & 0xFF)) > 0xFF);
}

static inline void adc8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint16_t result = (*dest) + val + cpu_get_flag(cpu, FLAG_CARRY);

	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_ZERO, ((uint8_t)result == 0));
	cpu_set_flag(cpu, FLAG_HALF_CARRY,
				 (((*dest) & 0x0F) + (val & 0x0F) + cpu_get_flag(cpu, FLAG_CARRY) > 0x0F));
	cpu_set_flag(cpu, FLAG_CARRY, (result > 0xFF));

	*dest = (uint8_t)(result & 0xFF);
}

static inline void sub8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t result = (*dest) - val;

	cpu_set_flag(cpu, FLAG_SUBTRACT, true);
	cpu_set_flag(cpu, FLAG_ZERO, (result == 0));
	cpu_set_flag(cpu, FLAG_HALF_CARRY, (((*dest) & 0x0F) < (val & 0x0F)));
	cpu_set_flag(cpu, FLAG_CARRY, (*dest) < val);

	*dest = result;
}

static inline void sbc8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t result = (*dest) - val - cpu_get_flag(cpu, FLAG_CARRY);

	cpu_set_flag(cpu, FLAG_SUBTRACT, true);
	cpu_set_flag(cpu, FLAG_ZERO, (result == 0));
	cpu_set_flag(cpu, FLAG_HALF_CARRY,
				 (((*dest) & 0x0F) < (val & 0x0F) + cpu_get_flag(cpu, FLAG_CARRY)));
	cpu_set_flag(cpu, FLAG_CARRY, (*dest) < val + cpu_get_flag(cpu, FLAG_CARRY));

	*dest = result;
}

static inline void and8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t result = (*dest) & val;

	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_ZERO, (result == 0));
	cpu_set_flag(cpu, FLAG_HALF_CARRY, true);
	cpu_set_flag(cpu, FLAG_CARRY, false);

	*dest = result;
}

static inline void xor8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t result = (*dest) ^ val;

	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, false);
	cpu_set_flag(cpu, FLAG_ZERO, (result == 0));

	*dest = result;
}

static inline void or8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t result = (*dest) | val;

	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, false);
	cpu_set_flag(cpu, FLAG_ZERO, (result == 0));

	*dest = result;
}

static inline void cp8(Cpu *cpu, uint8_t *dest, uint8_t val) {
	uint8_t original = *dest;
	sub8(cpu, dest, val);

	*dest = original;
}

static inline void jump_relative(Cpu *cpu, bool condition) {
	if (condition) {
		cpu->last_cycles += 12;
		int8_t offset = (int8_t)mmu_read_byte(cpu->mmu, cpu->PC++);
		cpu->PC += offset;
	} else {
		cpu->last_cycles += 8;
		cpu->PC++;
	}
}

static inline void jump(Cpu *cpu, bool condition) {
	if (condition) {
		cpu->last_cycles += 24;
		cpu->PC = mmu_read_short(cpu->mmu, cpu->PC);
	} else {
		cpu->last_cycles += 12;
		cpu->PC += 2;
	}
}

static inline void pop16(Cpu *cpu, uint16_t *dest) {
	*dest = mmu_read_short(cpu->mmu, cpu->SP);
	cpu->SP += 2;
}

static inline void push16(Cpu *cpu, uint16_t value) {
	cpu->SP -= 2;
	mmu_write_short(cpu->mmu, cpu->SP, value);
}

static inline void call(Cpu *cpu, bool condition) {
	uint16_t address = mmu_read_short(cpu->mmu, cpu->PC);
	cpu->PC += 2;

	if (condition) {
		cpu->last_cycles += 24;
		push16(cpu, cpu->PC);
		cpu->PC = address;
	} else {
		cpu->last_cycles += 12;
	}
}

static inline void call_imm(Cpu *cpu, uint8_t address) {
	push16(cpu, cpu->PC);
	cpu->PC = address;
}

static inline void ret_cond(Cpu *cpu, bool condition) {
	if (condition) {
		// cpu->PC = cpu_read_short(cpu, cpu->SP);
		// cpu->SP += 2;
		cpu->last_cycles += 20;
		pop16(cpu, &cpu->PC);
	} else {
		cpu->last_cycles += 8;
	}
}

static inline void rlc8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = (*dest >> 7) & 0x01;

	*dest <<= 1;
	*dest += carry;

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void rrc8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = *dest & 0x01;

	*dest >>= 1;
	*dest |= (carry << 7);

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void rla8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = (*dest >> 7) & 0x01;

	*dest <<= 1;
	*dest += cpu_get_flag(cpu, FLAG_CARRY);

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void rra8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = *dest & 0x01;

	*dest >>= 1;
	*dest |= (cpu_get_flag(cpu, FLAG_CARRY) << 7);

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void sla8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = (*dest >> 7) & 0x01;

	*dest <<= 1;

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void srl8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = *dest & 0x01;

	*dest >>= 1;

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void swap8(Cpu *cpu, uint8_t *dest) {
	uint8_t upper = *dest >> 4;
	uint8_t lower = *dest & 0x0F;

	*dest = (lower << 4) | upper;

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, false);
}

static inline void sra8(Cpu *cpu, uint8_t *dest) {
	uint8_t carry = *dest & 0x01;

	uint8_t msb = *dest >> 7;

	*dest >>= 1;
	*dest |= (msb << 7);

	cpu_set_flag(cpu, FLAG_ZERO, *dest == 0);
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
	cpu_set_flag(cpu, FLAG_CARRY, carry);
}

static inline void bit8(Cpu *cpu, uint8_t *dest, uint8_t bit) {
	cpu_set_flag(cpu, FLAG_ZERO, !((*dest >> bit) & 0x01));
	cpu_set_flag(cpu, FLAG_SUBTRACT, false);
	cpu_set_flag(cpu, FLAG_HALF_CARRY, true);
}

static inline void res8(Cpu *cpu, uint8_t *dest, uint8_t bit) {
	*dest &= ~(1 << bit);
}

static inline void set8(Cpu *cpu, uint8_t *dest, uint8_t bit) {
	*dest |= (1 << bit);
}

void cpu_execute_cb_opcode(Cpu *cpu, uint8_t opcode);

void cpu_execute_opcode(Cpu *cpu, uint8_t opcode) {
	// printf("Executing opcode: %02X\n", opcode);
	cpu->last_cycles = ticks[opcode];

	switch (opcode) {
		// NOP
		case 0x00:
			break;
		// LD BC, n16
		case 0x01:
			ld_r16_n16(cpu, &cpu->BC);
			break;
		// LD [BC], A
		case 0x02:
			mmu_write_byte(cpu->mmu,cpu->BC, cpu->A);
			break;
		// INC BC
		case 0x03:
			inc16(cpu, &cpu->BC);
			break;
		// INC B
		case 0x04:
			inc8(cpu, &cpu->B);
			break;

		// DEC B
		case 0x05:
			dec8(cpu, &cpu->B);
			break;

		// LD B, n8
		case 0x06:
			ld_r8_n8(cpu, &cpu->B);
			break;

		// RLCA
		case 0x07: {
			uint8_t carry = (cpu->A >> 7) & 0x01;

			cpu->A <<= 1;
			cpu->A += carry;

			cpu_set_flag(cpu, FLAG_ZERO, false);
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			cpu_set_flag(cpu, FLAG_CARRY, carry);
			break;
		}

		// LD [a16], SP
		case 0x08:
			mmu_write_short(cpu->mmu, mmu_read_short(cpu->mmu, cpu->PC), cpu->SP);
			cpu->PC += 2;
			break;

		// ADD HL, BC
		case 0x09:
			add_reg16_reg16(cpu, &cpu->HL, &cpu->BC);
			break;

		// LD A, [BC]
		case 0x0A:
			cpu->A =mmu_read_byte(cpu->mmu, cpu->BC);
			break;
		// DEC BC
		case 0x0B:
			dec16(cpu, &cpu->BC);
			break;

		// INC C
		case 0x0C:
			inc8(cpu, &cpu->C);
			break;

		// DEC C
		case 0x0D:
			dec8(cpu, &cpu->C);
			break;

		// LD C, n8
		case 0x0E:
			ld_r8_n8(cpu, &cpu->C);
			break;

		// RRCA
		case 0x0F: {
			uint8_t carry = cpu->A & 0x01;

			cpu->A >>= 1;
			cpu->A |= (carry << 7);

			cpu_set_flag(cpu, FLAG_ZERO, false);
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			cpu_set_flag(cpu, FLAG_CARRY, carry);
			break;
		}
		// STOP n8
		case 0x10:
			cpu->PC++;
			// TODO: Handle STOP
			break;

		// LD DE, n16
		case 0x11:
			ld_r16_n16(cpu, &cpu->DE);
			break;

		// LD [DE], A
		case 0x12:
			mmu_write_byte(cpu->mmu,cpu->DE, cpu->A);
			break;

		// INC DE
		case 0x13:
			inc16(cpu, &cpu->DE);
			break;

		// INC D
		case 0x14:
			inc8(cpu, &cpu->D);
			break;

		// DEC D
		case 0x15:
			dec8(cpu, &cpu->D);
			break;

		// LD D, n8
		case 0x16:
			ld_r8_n8(cpu, &cpu->D);
			break;

		// RLA
		case 0x17: {
			uint8_t carry = (cpu->A >> 7) & 0x01;

			cpu->A <<= 1;
			cpu->A += cpu_get_flag(cpu, FLAG_CARRY);

			cpu_set_flag(cpu, FLAG_ZERO, false);
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			cpu_set_flag(cpu, FLAG_CARRY, carry);
			break;
		}

		// JR e8
		case 0x18:
			jump_relative(cpu, true);
			break;

		// ADD HL, DE
		case 0x19:
			add_reg16_reg16(cpu, &cpu->HL, &cpu->DE);
			break;

		// LD A, [DE]
		case 0x1A:
			cpu->A =mmu_read_byte(cpu->mmu, cpu->DE);
			break;

		// DEC DE
		case 0x1B:
			dec16(cpu, &cpu->DE);
			break;

		// INC E
		case 0x1C:
			inc8(cpu, &cpu->E);
			break;

		// DEC E
		case 0x1D:
			dec8(cpu, &cpu->E);
			break;

		// LD E, n8
		case 0x1E:
			ld_r8_n8(cpu, &cpu->E);
			break;

		// RRA
		case 0x1F: {
			uint8_t carry = cpu->A & 0x01;

			cpu->A >>= 1;
			cpu->A |= (cpu_get_flag(cpu, FLAG_CARRY) << 7);

			cpu_set_flag(cpu, FLAG_ZERO, false);
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			cpu_set_flag(cpu, FLAG_CARRY, carry);
			break;
		}

		// JR NZ, e8
		case 0x20: {
			jump_relative(cpu, !cpu_get_flag(cpu, FLAG_ZERO));
			break;
		}

		// LD HL, n16
		case 0x21:
			ld_r16_n16(cpu, &cpu->HL);
			break;

		// LD [HL+], A
		case 0x22:
			mmu_write_byte(cpu->mmu,cpu->HL++, cpu->A);
			break;

		// INC HL
		case 0x23:
			inc16(cpu, &cpu->HL);
			break;

		// INC H
		case 0x24:
			inc8(cpu, &cpu->H);
			break;

		// DEC H
		case 0x25:
			dec8(cpu, &cpu->H);
			break;

		// LD H, n8
		case 0x26:
			ld_r8_n8(cpu, &cpu->H);
			break;

		// DAA
		case 0x27: {
			uint8_t correction = 0;
			bool set_carry = false;

			if (cpu_get_flag(cpu, FLAG_SUBTRACT)) {
				// After subtraction
				if (cpu_get_flag(cpu, FLAG_HALF_CARRY)) {
					correction |= 0x06;
				}
				if (cpu_get_flag(cpu, FLAG_CARRY)) {
					correction |= 0x60;
				}
				cpu->A -= correction;
			} else {
				// After addition
				if (cpu_get_flag(cpu, FLAG_HALF_CARRY) || (cpu->A & 0x0F) > 0x09) {
					correction |= 0x06;
				}
				if (cpu_get_flag(cpu, FLAG_CARRY) || cpu->A > 0x99) {
					correction |= 0x60;
					set_carry = true;
				}
				cpu->A += correction;
			}

			cpu_set_flag(cpu, FLAG_ZERO, cpu->A == 0);
			// N flag unchanged
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			if (set_carry) {
				cpu_set_flag(cpu, FLAG_CARRY, true);
			}
			break;
		}

		// JR Z, e8
		case 0x28: {
			jump_relative(cpu, cpu_get_flag(cpu, FLAG_ZERO));
			break;
		}

		// ADD HL, HL
		case 0x29:
			add_reg16_reg16(cpu, &cpu->HL, &cpu->HL);
			break;

		// LD A, [HL+]
		case 0x2A:
			cpu->A =mmu_read_byte(cpu->mmu, cpu->HL++);
			break;

		// DEC HL
		case 0x2B:
			dec16(cpu, &cpu->HL);
			break;

		// INC L
		case 0x2C:
			inc8(cpu, &cpu->L);
			break;

		// DEC L
		case 0x2D:
			dec8(cpu, &cpu->L);
			break;

		// LD L, n8
		case 0x2E:
			ld_r8_n8(cpu, &cpu->L);
			break;

		// CPL
		case 0x2F:
			cpu->A = ~cpu->A;
			cpu_set_flag(cpu, FLAG_SUBTRACT, true);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, true);
			break;

		// JR NC, e8
		case 0x30: {
			jump_relative(cpu, !cpu_get_flag(cpu, FLAG_CARRY));
			break;
		}

		// LD SP, n16
		case 0x31:
			ld_r16_n16(cpu, &cpu->SP);
			break;

		// LD [HL-], A
		case 0x32:
			mmu_write_byte(cpu->mmu,cpu->HL--, cpu->A);
			break;

		// INC SP
		case 0x33:
			inc16(cpu, &cpu->SP);
			break;

		// INC [HL]
		case 0x34: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			inc8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// DEC [HL]
		case 0x35: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			dec8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// LD [HL], n8
		case 0x36:
			mmu_write_byte(cpu->mmu,cpu->HL,mmu_read_byte(cpu->mmu, cpu->PC++));
			break;

		// SCF
		case 0x37:
			cpu_set_flag(cpu, FLAG_CARRY, true);
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			break;

		// JR C, e8
		case 0x38: {
			jump_relative(cpu, cpu_get_flag(cpu, FLAG_CARRY));
			break;
		}

		// ADD HL, SP
		case 0x39:
			add_reg16_reg16(cpu, &cpu->HL, &cpu->SP);
			break;

		// LD A, [HL-]
		case 0x3A:
			cpu->A =mmu_read_byte(cpu->mmu, cpu->HL--);
			break;

		// DEC SP
		case 0x3B:
			dec16(cpu, &cpu->SP);
			break;

		// INC A
		case 0x3C:
			inc8(cpu, &cpu->A);
			break;

		// DEC A
		case 0x3D:
			dec8(cpu, &cpu->A);
			break;

		// LD A, n8
		case 0x3E:
			ld_r8_n8(cpu, &cpu->A);
			break;

		// CCF
		case 0x3F:
			cpu_set_flag(cpu, FLAG_CARRY, !cpu_get_flag(cpu, FLAG_CARRY));
			cpu_set_flag(cpu, FLAG_SUBTRACT, false);
			cpu_set_flag(cpu, FLAG_HALF_CARRY, false);
			break;

		// LD B, B
		case 0x40:
			cpu->B = cpu->B;
			break;

		// LD B, C
		case 0x41:
			cpu->B = cpu->C;
			break;

		// LD B, D
		case 0x42:
			cpu->B = cpu->D;
			break;

		// LD B, E
		case 0x43:
			cpu->B = cpu->E;
			break;

		// LD B, H
		case 0x44:
			cpu->B = cpu->H;
			break;

		// LD B, L
		case 0x45:
			cpu->B = cpu->L;
			break;

		// LD B, [HL]
		case 0x46:
			cpu->B =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD B, A
		case 0x47:
			cpu->B = cpu->A;
			break;

		// LD C, B
		case 0x48:
			cpu->C = cpu->B;
			break;

		// LD C, C
		case 0x49:
			cpu->C = cpu->C;
			break;

		// LD C, D
		case 0x4A:
			cpu->C = cpu->D;
			break;

		// LD C, E
		case 0x4B:
			cpu->C = cpu->E;
			break;

		// LD C, H
		case 0x4C:
			cpu->C = cpu->H;
			break;

		// LD C, L
		case 0x4D:
			cpu->C = cpu->L;
			break;

		// LD C, [HL]
		case 0x4E:
			cpu->C =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD C, A
		case 0x4F:
			cpu->C = cpu->A;
			break;

		// LD D, B
		case 0x50:
			cpu->D = cpu->B;
			break;

		// LD D, C
		case 0x51:
			cpu->D = cpu->C;
			break;

		// LD D, D
		case 0x52:
			cpu->D = cpu->D;
			break;

		// LD D, E
		case 0x53:
			cpu->D = cpu->E;
			break;

		// LD D, H
		case 0x54:
			cpu->D = cpu->H;
			break;

		// LD D, L
		case 0x55:
			cpu->D = cpu->L;
			break;

		// LD D, [HL]
		case 0x56:
			cpu->D =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD D, A
		case 0x57:
			cpu->D = cpu->A;
			break;

		// LD E, B
		case 0x58:
			cpu->E = cpu->B;
			break;

		// LD E, C
		case 0x59:
			cpu->E = cpu->C;
			break;

		// LD E, D
		case 0x5A:
			cpu->E = cpu->D;
			break;

		// LD E, E
		case 0x5B:
			cpu->E = cpu->E;
			break;

		// LD E, H
		case 0x5C:
			cpu->E = cpu->H;
			break;

		// LD E, L
		case 0x5D:
			cpu->E = cpu->L;
			break;

		// LD E, [HL]
		case 0x5E:
			cpu->E =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD E, A
		case 0x5F:
			cpu->E = cpu->A;
			break;

		// LD H, B
		case 0x60:
			cpu->H = cpu->B;
			break;

		// LD H, C
		case 0x61:
			cpu->H = cpu->C;
			break;

		// LD H, D
		case 0x62:
			cpu->H = cpu->D;
			break;

		// LD H, E
		case 0x63:
			cpu->H = cpu->E;
			break;

		// LD H, H
		case 0x64:
			cpu->H = cpu->H;
			break;

		// LD H, L
		case 0x65:
			cpu->H = cpu->L;
			break;

		// LD H, [HL]
		case 0x66:
			cpu->H =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD H, A
		case 0x67:
			cpu->H = cpu->A;
			break;

		// LD L, B
		case 0x68:
			cpu->L = cpu->B;
			break;

		// LD L, C
		case 0x69:
			cpu->L = cpu->C;
			break;

		// LD L, D
		case 0x6A:
			cpu->L = cpu->D;
			break;

		// LD L, E
		case 0x6B:
			cpu->L = cpu->E;
			break;

		// LD L, H
		case 0x6C:
			cpu->L = cpu->H;
			break;

		// LD L, L
		case 0x6D:
			cpu->L = cpu->L;
			break;

		// LD L, [HL]
		case 0x6E:
			cpu->L =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD L, A
		case 0x6F:
			cpu->L = cpu->A;
			break;

		// LD [HL], B
		case 0x70:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->B);
			break;

		// LD [HL], C
		case 0x71:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->C);
			break;

		// LD [HL], D
		case 0x72:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->D);
			break;

		// LD [HL], E
		case 0x73:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->E);
			break;

		// LD [HL], H
		case 0x74:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->H);
			break;

		// LD [HL], L
		case 0x75:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->L);
			break;

		// HALT
		case 0x76:
			// TODO: Halt bug
			cpu->halt = true;
			break;

		// LD [HL], A
		case 0x77:
			mmu_write_byte(cpu->mmu,cpu->HL, cpu->A);
			break;

		// LD A, B
		case 0x78:
			cpu->A = cpu->B;
			break;

		// LD A, C
		case 0x79:
			cpu->A = cpu->C;
			break;

		// LD A, D
		case 0x7A:
			cpu->A = cpu->D;
			break;

		// LD A, E
		case 0x7B:
			cpu->A = cpu->E;
			break;

		// LD A, H
		case 0x7C:
			cpu->A = cpu->H;
			break;

		// LD A, L
		case 0x7D:
			cpu->A = cpu->L;
			break;

		// LD A, [HL]
		case 0x7E:
			cpu->A =mmu_read_byte(cpu->mmu, cpu->HL);
			break;

		// LD A, A
		case 0x7F:
			cpu->A = cpu->A;
			break;

		// ADD A, B
		case 0x80:
			add_reg8_reg8(cpu, &cpu->A, &cpu->B);
			break;

		// ADD A, C
		case 0x81:
			add_reg8_reg8(cpu, &cpu->A, &cpu->C);
			break;

		// ADD A, D
		case 0x82:
			add_reg8_reg8(cpu, &cpu->A, &cpu->D);
			break;

		// ADD A, E
		case 0x83:
			add_reg8_reg8(cpu, &cpu->A, &cpu->E);
			break;

		// ADD A, H
		case 0x84:
			add_reg8_reg8(cpu, &cpu->A, &cpu->H);
			break;

		// ADD A, L
		case 0x85:
			add_reg8_reg8(cpu, &cpu->A, &cpu->L);
			break;

		// ADD A, [HL]
		case 0x86: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			add_reg8_reg8(cpu, &cpu->A, &value);
			break;
		}

		// ADD A, A
		case 0x87:
			add_reg8_reg8(cpu, &cpu->A, &cpu->A);
			break;

		// ADC A, B
		case 0x88:
			adc8(cpu, &cpu->A, cpu->B);
			break;

		// ADC A, C
		case 0x89:
			adc8(cpu, &cpu->A, cpu->C);
			break;

		// ADC A, D
		case 0x8A:
			adc8(cpu, &cpu->A, cpu->D);
			break;

		// ADC A, E
		case 0x8B:
			adc8(cpu, &cpu->A, cpu->E);
			break;

		// ADC A, H
		case 0x8C:
			adc8(cpu, &cpu->A, cpu->H);
			break;

		// ADC A, L
		case 0x8D:
			adc8(cpu, &cpu->A, cpu->L);
			break;

		// ADC A, [HL]
		case 0x8E:
			adc8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// ADC A, A
		case 0x8F:
			adc8(cpu, &cpu->A, cpu->A);
			break;

		// SUB A, B
		case 0x90:
			sub8(cpu, &cpu->A, cpu->B);
			break;

		// SUB A, C
		case 0x91:
			sub8(cpu, &cpu->A, cpu->C);
			break;

		// SUB A, D
		case 0x92:
			sub8(cpu, &cpu->A, cpu->D);
			break;

		// SUB A, E
		case 0x93:
			sub8(cpu, &cpu->A, cpu->E);
			break;

		// SUB A, H
		case 0x94:
			sub8(cpu, &cpu->A, cpu->H);
			break;

		// SUB A, L
		case 0x95:
			sub8(cpu, &cpu->A, cpu->L);
			break;

		// SUB A, [HL]
		case 0x96:
			sub8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// SUB A, A
		case 0x97:
			sub8(cpu, &cpu->A, cpu->A);
			break;

		// SBC A, B
		case 0x98:
			sbc8(cpu, &cpu->A, cpu->B);
			break;

		// SBC A, C
		case 0x99:
			sbc8(cpu, &cpu->A, cpu->C);
			break;

		// SBC A, D
		case 0x9A:
			sbc8(cpu, &cpu->A, cpu->D);
			break;

		// SBC A, E
		case 0x9B:
			sbc8(cpu, &cpu->A, cpu->E);
			break;

		// SBC A, H
		case 0x9C:
			sbc8(cpu, &cpu->A, cpu->H);
			break;

		// SBC A, L
		case 0x9D:
			sbc8(cpu, &cpu->A, cpu->L);
			break;

		// SBC A, [HL]
		case 0x9E:
			sbc8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// SBC A, A
		case 0x9F:
			sbc8(cpu, &cpu->A, cpu->A);
			break;

		// AND A, B
		case 0xA0:
			and8(cpu, &cpu->A, cpu->B);
			break;

		// AND A, C
		case 0xA1:
			and8(cpu, &cpu->A, cpu->C);
			break;

		// AND A, D
		case 0xA2:
			and8(cpu, &cpu->A, cpu->D);
			break;

		// AND A, E
		case 0xA3:
			and8(cpu, &cpu->A, cpu->E);
			break;

		// AND A, H
		case 0xA4:
			and8(cpu, &cpu->A, cpu->H);
			break;

		// AND A, L
		case 0xA5:
			and8(cpu, &cpu->A, cpu->L);
			break;

		// AND A, [HL]
		case 0xA6:
			and8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// AND A, A
		case 0xA7:
			and8(cpu, &cpu->A, cpu->A);
			break;

		// XOR A, B
		case 0xA8:
			xor8(cpu, &cpu->A, cpu->B);
			break;

		// XOR A, C
		case 0xA9:
			xor8(cpu, &cpu->A, cpu->C);
			break;

		// XOR A, D
		case 0xAA:
			xor8(cpu, &cpu->A, cpu->D);
			break;

		// XOR A, E
		case 0xAB:
			xor8(cpu, &cpu->A, cpu->E);
			break;

		// XOR A, H
		case 0xAC:
			xor8(cpu, &cpu->A, cpu->H);
			break;

		// XOR A, L
		case 0xAD:
			xor8(cpu, &cpu->A, cpu->L);
			break;

		// XOR A, [HL]
		case 0xAE:
			xor8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// XOR A, A
		case 0xAF:
			xor8(cpu, &cpu->A, cpu->A);
			break;

		// OR A, B
		case 0xB0:
			or8(cpu, &cpu->A, cpu->B);
			break;

		// OR A, C
		case 0xB1:
			or8(cpu, &cpu->A, cpu->C);
			break;

		// OR A, D
		case 0xB2:
			or8(cpu, &cpu->A, cpu->D);
			break;

		// OR A, E
		case 0xB3:
			or8(cpu, &cpu->A, cpu->E);
			break;

		// OR A, H
		case 0xB4:
			or8(cpu, &cpu->A, cpu->H);
			break;

		// OR A, L
		case 0xB5:
			or8(cpu, &cpu->A, cpu->L);
			break;

		// OR A, [HL]
		case 0xB6:
			or8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// OR A, A
		case 0xB7:
			or8(cpu, &cpu->A, cpu->A);
			break;

		// CP A, B
		case 0xB8:
			cp8(cpu, &cpu->A, cpu->B);
			break;

		// CP A, C
		case 0xB9:
			cp8(cpu, &cpu->A, cpu->C);
			break;

		// CP A, D
		case 0xBA:
			cp8(cpu, &cpu->A, cpu->D);
			break;

		// CP A, E
		case 0xBB:
			cp8(cpu, &cpu->A, cpu->E);
			break;

		// CP A, H
		case 0xBC:
			cp8(cpu, &cpu->A, cpu->H);
			break;

		// CP A, L
		case 0xBD:
			cp8(cpu, &cpu->A, cpu->L);
			break;

		// CP A, [HL]
		case 0xBE:
			cp8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->HL));
			break;

		// CP A, A
		case 0xBF:
			cp8(cpu, &cpu->A, cpu->A);
			break;

		// RET NZ
		case 0xC0:
			ret_cond(cpu, !cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// POP BC
		case 0xC1:
			pop16(cpu, &cpu->BC);
			break;

		// JP NZ, a16
		case 0xC2:
			jump(cpu, !cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// JP a16
		case 0xC3:
			jump(cpu, true);
			break;

		// CALL NZ, a16
		case 0xC4:
			call(cpu, !cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// PUSH BC
		case 0xC5:
			push16(cpu, cpu->BC);
			break;

		// ADD A, n8
		case 0xC6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->PC++);
			add_reg8_reg8(cpu, &cpu->A, &value);
			break;
		}

		// RST $00
		case 0xC7:
			call_imm(cpu, 0x00);
			break;

		// RET Z
		case 0xC8:
			ret_cond(cpu, cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// RET
		case 0xC9:
			ret_cond(cpu, true);
			break;

		// JP Z, a16
		case 0xCA:
			jump(cpu, cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// PREFIX CB
		case 0xCB:
			cpu_execute_cb_opcode(cpu,mmu_read_byte(cpu->mmu, cpu->PC++));
			break;

		// CALL Z, a16
		case 0xCC:
			call(cpu, cpu_get_flag(cpu, FLAG_ZERO));
			break;

		// CALL a16
		case 0xCD:
			call(cpu, true);
			break;

		// ADC A, n8
		case 0xCE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->PC++);
			adc8(cpu, &cpu->A, value);
			break;
		}

		// RST $08
		case 0xCF:
			call_imm(cpu, 0x08);
			break;

		// RET NC
		case 0xD0:
			ret_cond(cpu, !cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// POP DE
		case 0xD1:
			pop16(cpu, &cpu->DE);
			break;

		// JP NC, a16
		case 0xD2:
			jump(cpu, !cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// UNUSED
		case 0xD3:
			break;

		// CALL NC, a16
		case 0xD4:
			call(cpu, !cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// PUSH DE
		case 0xD5:
			push16(cpu, cpu->DE);
			break;

		// SUB A, n8
		case 0xD6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->PC++);
			sub8(cpu, &cpu->A, value);
			break;
		}

		// RST $10
		case 0xD7:
			call_imm(cpu, 0x10);
			break;

		// RET C
		case 0xD8:
			ret_cond(cpu, cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// RETI
		case 0xD9:
			cpu->IME = true;
			ret_cond(cpu, true);
			break;

		// JP C, a16
		case 0xDA:
			jump(cpu, cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// UNUSED
		case 0xDB:
			break;

		// CALL C, a16
		case 0xDC:
			call(cpu, cpu_get_flag(cpu, FLAG_CARRY));
			break;

		// UNUSED
		case 0xDD:
			break;

		// SBC A, n8
		case 0xDE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->PC++);
			sbc8(cpu, &cpu->A, value);
			break;
		}

		// RST $18
		case 0xDF:
			call_imm(cpu, 0x18);
			break;

		// LDH [a8], A
		case 0xE0: {
			uint8_t address =mmu_read_byte(cpu->mmu, cpu->PC++);
			mmu_write_byte(cpu->mmu,0xFF00 + address, cpu->A);
			break;
		}

		// POP HL
		case 0xE1:
			pop16(cpu, &cpu->HL);
			break;

		// LDH [C], A
		case 0xE2:
			mmu_write_byte(cpu->mmu,0xFF00 + cpu->C, cpu->A);
			break;

		// UNUSED
		case 0xE3:
			break;

		// UNUSED
		case 0xE4:
			break;

		// PUSH HL
		case 0xE5:
			push16(cpu, cpu->HL);
			break;

		// AND A, n8
		case 0xE6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->PC++);
			and8(cpu, &cpu->A, value);
			break;
		}

		// RST $20
		case 0xE7:
			call_imm(cpu, 0x20);
			break;

		// ADD SP, e8
		case 0xE8: {
			int8_t offset = (int8_t)mmu_read_byte(cpu->mmu, cpu->PC++);
			add_reg16_e8(cpu, &cpu->SP, offset);
			break;
		}

		// JP HL
		case 0xE9:
			cpu->PC = cpu->HL;
			break;

		// LD [a16], A
		case 0xEA:
			mmu_write_byte(cpu->mmu,mmu_read_short(cpu->mmu, cpu->PC), cpu->A);
			cpu->PC += 2;
			break;

		// UNUSED
		case 0xEB:
			break;

		// UNUSED
		case 0xEC:
			break;

		// UNUSED
		case 0xED:
			break;

		// XOR A, n8
		case 0xEE:
			xor8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->PC++));
			break;

		// RST $28
		case 0xEF:
			call_imm(cpu, 0x28);
			break;

		// LDH A, [a8]
		case 0xF0: {
			uint8_t address =mmu_read_byte(cpu->mmu, cpu->PC++);
			cpu->A =mmu_read_byte(cpu->mmu, 0xFF00 + address);
			break;
		}

		// POP AF
		case 0xF1:
			pop16(cpu, &cpu->AF);
			cpu->F &= 0xf0;
			break;

		// LDH A, [C]
		case 0xF2:
			cpu->A =mmu_read_byte(cpu->mmu, 0xFF00 + cpu->C);
			break;

		// DI
		case 0xF3:
			cpu->IME = false;
			break;

		// UNUSED
		case 0xF4:
			break;

		// PUSH AF
		case 0xF5:
			push16(cpu, cpu->AF);
			break;

		// OR A, n8
		case 0xF6:
			or8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->PC++));
			break;

		// RST $30
		case 0xF7:
			call_imm(cpu, 0x30);
			break;

		// LD HL, SP + e8
		case 0xF8: {
			uint16_t res = cpu->SP;
			int8_t offset = (int8_t)mmu_read_byte(cpu->mmu, cpu->PC++);
			add_reg16_e8(cpu, &res, offset);
			cpu->HL = res;
			break;
		}

		// LD SP, HL
		case 0xF9:
			cpu->SP = cpu->HL;
			break;

		// LD A, [a16]
		case 0xFA:
			cpu->A =mmu_read_byte(cpu->mmu, mmu_read_short(cpu->mmu, cpu->PC));
			cpu->PC += 2;
			break;

		// EI
		case 0xFB:
			cpu->IME = true;
			break;

		// UNUSED
		case 0xFC:
			break;

		// UNUSED
		case 0xFD:
			break;

		// CP A, n8
		case 0xFE:
			cp8(cpu, &cpu->A,mmu_read_byte(cpu->mmu, cpu->PC++));
			break;

		// RST $38
		case 0xFF:
			call_imm(cpu, 0x38);
			break;

		default:
			printf("Unknown opcode: %02X\n", opcode);
			break;
	}
}

void cpu_execute_cb_opcode(Cpu *cpu, uint8_t opcode) {
	cpu->last_cycles += ticks_prefixed[opcode];

	switch (opcode) {
		// RLC B
		case 0x00:
			rlc8(cpu, &cpu->B);
			break;

		// RLC C
		case 0x01:
			rlc8(cpu, &cpu->C);
			break;

		// RLC D
		case 0x02:
			rlc8(cpu, &cpu->D);
			break;

		// RLC E
		case 0x03:
			rlc8(cpu, &cpu->E);
			break;

		// RLC H
		case 0x04:
			rlc8(cpu, &cpu->H);
			break;

		// RLC L
		case 0x05:
			rlc8(cpu, &cpu->L);
			break;

		// RLC [HL]
		case 0x06: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			rlc8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RLC A
		case 0x07:
			rlc8(cpu, &cpu->A);
			break;

		// RRC B
		case 0x08:
			rrc8(cpu, &cpu->B);
			break;

		// RRC C
		case 0x09:
			rrc8(cpu, &cpu->C);
			break;

		// RRC D
		case 0x0A:
			rrc8(cpu, &cpu->D);
			break;

		// RRC E
		case 0x0B:
			rrc8(cpu, &cpu->E);
			break;

		// RRC H
		case 0x0C:
			rrc8(cpu, &cpu->H);
			break;

		// RRC L
		case 0x0D:
			rrc8(cpu, &cpu->L);
			break;

		// RRC [HL]
		case 0x0E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			rrc8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RRC A
		case 0x0F:
			rrc8(cpu, &cpu->A);
			break;

		// RL B
		case 0x10:
			rla8(cpu, &cpu->B);
			break;

		// RL C
		case 0x11:
			rla8(cpu, &cpu->C);
			break;

		// RL D
		case 0x12:
			rla8(cpu, &cpu->D);
			break;

		// RL E
		case 0x13:
			rla8(cpu, &cpu->E);
			break;

		// RL H
		case 0x14:
			rla8(cpu, &cpu->H);
			break;

		// RL L
		case 0x15:
			rla8(cpu, &cpu->L);
			break;

		// RL [HL]
		case 0x16: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			rla8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RL A
		case 0x17:
			rla8(cpu, &cpu->A);
			break;

		// RR B
		case 0x18:
			rra8(cpu, &cpu->B);
			break;

		// RR C
		case 0x19:
			rra8(cpu, &cpu->C);
			break;

		// RR D
		case 0x1A:
			rra8(cpu, &cpu->D);
			break;

		// RR E
		case 0x1B:
			rra8(cpu, &cpu->E);
			break;

		// RR H
		case 0x1C:
			rra8(cpu, &cpu->H);
			break;

		// RR L
		case 0x1D:
			rra8(cpu, &cpu->L);
			break;

		// RR [HL]
		case 0x1E: {
			uint8_t value = mmu_read_byte(cpu->mmu, cpu->HL);
			rra8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RR A
		case 0x1F:
			rra8(cpu, &cpu->A);
			break;

		// SLA B
		case 0x20:
			sla8(cpu, &cpu->B);
			break;

		// SLA C
		case 0x21:
			sla8(cpu, &cpu->C);
			break;

		// SLA D
		case 0x22:
			sla8(cpu, &cpu->D);
			break;

		// SLA E
		case 0x23:
			sla8(cpu, &cpu->E);
			break;

		// SLA H
		case 0x24:
			sla8(cpu, &cpu->H);
			break;

		// SLA L
		case 0x25:
			sla8(cpu, &cpu->L);
			break;

		// SLA [HL]
		case 0x26: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			sla8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SLA A
		case 0x27:
			sla8(cpu, &cpu->A);
			break;

		// SRA B
		case 0x28:
			sra8(cpu, &cpu->B);
			break;

		// SRA C
		case 0x29:
			sra8(cpu, &cpu->C);
			break;

		// SRA D
		case 0x2A:
			sra8(cpu, &cpu->D);
			break;

		// SRA E
		case 0x2B:
			sra8(cpu, &cpu->E);
			break;

		// SRA H
		case 0x2C:
			sra8(cpu, &cpu->H);
			break;

		// SRA L
		case 0x2D:
			sra8(cpu, &cpu->L);
			break;

		// SRA [HL]
		case 0x2E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			sra8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SRA A
		case 0x2F:
			sra8(cpu, &cpu->A);
			break;

		// SWAP B
		case 0x30:
			swap8(cpu, &cpu->B);
			break;

		// SWAP C
		case 0x31:
			swap8(cpu, &cpu->C);
			break;

		// SWAP D
		case 0x32:
			swap8(cpu, &cpu->D);
			break;

		// SWAP E
		case 0x33:
			swap8(cpu, &cpu->E);
			break;

		// SWAP H
		case 0x34:
			swap8(cpu, &cpu->H);
			break;

		// SWAP L
		case 0x35:
			swap8(cpu, &cpu->L);
			break;

		// SWAP [HL]
		case 0x36: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			swap8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SWAP A
		case 0x37:
			swap8(cpu, &cpu->A);
			break;

		// SRL B
		case 0x38:
			srl8(cpu, &cpu->B);
			break;

		// SRL C
		case 0x39:
			srl8(cpu, &cpu->C);
			break;

		// SRL D
		case 0x3A:
			srl8(cpu, &cpu->D);
			break;

		// SRL E
		case 0x3B:
			srl8(cpu, &cpu->E);
			break;

		// SRL H
		case 0x3C:
			srl8(cpu, &cpu->H);
			break;

		// SRL L
		case 0x3D:
			srl8(cpu, &cpu->L);
			break;

		// SRL [HL]
		case 0x3E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			srl8(cpu, &value);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SRL A
		case 0x3F:
			srl8(cpu, &cpu->A);
			break;

		// BIT 0, B
		case 0x40:
			bit8(cpu, &cpu->B, 0);
			break;

		// BIT 0, C
		case 0x41:
			bit8(cpu, &cpu->C, 0);
			break;

		// BIT 0, D
		case 0x42:
			bit8(cpu, &cpu->D, 0);
			break;

		// BIT 0, E
		case 0x43:
			bit8(cpu, &cpu->E, 0);
			break;

		// BIT 0, H
		case 0x44:
			bit8(cpu, &cpu->H, 0);
			break;

		// BIT 0, L
		case 0x45:
			bit8(cpu, &cpu->L, 0);
			break;

		// BIT 0, [HL]
		case 0x46: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 0);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 0, A
		case 0x47:
			bit8(cpu, &cpu->A, 0);
			break;

		// BIT 1, B
		case 0x48:
			bit8(cpu, &cpu->B, 1);
			break;

		// BIT 1, C
		case 0x49:
			bit8(cpu, &cpu->C, 1);
			break;

		// BIT 1, D
		case 0x4A:
			bit8(cpu, &cpu->D, 1);
			break;

		// BIT 1, E
		case 0x4B:
			bit8(cpu, &cpu->E, 1);
			break;

		// BIT 1, H
		case 0x4C:
			bit8(cpu, &cpu->H, 1);
			break;

		// BIT 1, L
		case 0x4D:
			bit8(cpu, &cpu->L, 1);
			break;

		// BIT 1, [HL]
		case 0x4E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 1);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 1, A
		case 0x4F:
			bit8(cpu, &cpu->A, 1);
			break;

		// BIT 2, B
		case 0x50:
			bit8(cpu, &cpu->B, 2);
			break;

		// BIT 2, C
		case 0x51:
			bit8(cpu, &cpu->C, 2);
			break;

		// BIT 2, D
		case 0x52:
			bit8(cpu, &cpu->D, 2);
			break;

		// BIT 2, E
		case 0x53:
			bit8(cpu, &cpu->E, 2);
			break;

		// BIT 2, H
		case 0x54:
			bit8(cpu, &cpu->H, 2);
			break;

		// BIT 2, L
		case 0x55:
			bit8(cpu, &cpu->L, 2);
			break;

		// BIT 2, [HL]
		case 0x56: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 2);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 2, A
		case 0x57:
			bit8(cpu, &cpu->A, 2);
			break;

		// BIT 3, B
		case 0x58:
			bit8(cpu, &cpu->B, 3);
			break;

		// BIT 3, C
		case 0x59:
			bit8(cpu, &cpu->C, 3);
			break;

		// BIT 3, D
		case 0x5A:
			bit8(cpu, &cpu->D, 3);
			break;

		// BIT 3, E
		case 0x5B:
			bit8(cpu, &cpu->E, 3);
			break;

		// BIT 3, H
		case 0x5C:
			bit8(cpu, &cpu->H, 3);
			break;

		// BIT 3, L
		case 0x5D:
			bit8(cpu, &cpu->L, 3);
			break;

		// BIT 3, [HL]
		case 0x5E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 3);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 3, A
		case 0x5F:
			bit8(cpu, &cpu->A, 3);
			break;

		// BIT 4, B
		case 0x60:
			bit8(cpu, &cpu->B, 4);
			break;

		// BIT 4, C
		case 0x61:
			bit8(cpu, &cpu->C, 4);
			break;

		// BIT 4, D
		case 0x62:
			bit8(cpu, &cpu->D, 4);
			break;

		// BIT 4, E
		case 0x63:
			bit8(cpu, &cpu->E, 4);
			break;

		// BIT 4, H
		case 0x64:
			bit8(cpu, &cpu->H, 4);
			break;

		// BIT 4, L
		case 0x65:
			bit8(cpu, &cpu->L, 4);
			break;

		// BIT 4, [HL]
		case 0x66: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 4);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 4, A
		case 0x67:
			bit8(cpu, &cpu->A, 4);
			break;

		// BIT 5, B
		case 0x68:
			bit8(cpu, &cpu->B, 5);
			break;

		// BIT 5, C
		case 0x69:
			bit8(cpu, &cpu->C, 5);
			break;

		// BIT 5, D
		case 0x6A:
			bit8(cpu, &cpu->D, 5);
			break;

		// BIT 5, E
		case 0x6B:
			bit8(cpu, &cpu->E, 5);
			break;

		// BIT 5, H
		case 0x6C:
			bit8(cpu, &cpu->H, 5);
			break;

		// BIT 5, L
		case 0x6D:
			bit8(cpu, &cpu->L, 5);
			break;

		// BIT 5, [HL]
		case 0x6E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 5);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 5, A
		case 0x6F:
			bit8(cpu, &cpu->A, 5);
			break;

		// BIT 6, B
		case 0x70:
			bit8(cpu, &cpu->B, 6);
			break;

		// BIT 6, C
		case 0x71:
			bit8(cpu, &cpu->C, 6);
			break;

		// BIT 6, D
		case 0x72:
			bit8(cpu, &cpu->D, 6);
			break;

		// BIT 6, E
		case 0x73:
			bit8(cpu, &cpu->E, 6);
			break;

		// BIT 6, H
		case 0x74:
			bit8(cpu, &cpu->H, 6);
			break;

		// BIT 6, L
		case 0x75:
			bit8(cpu, &cpu->L, 6);
			break;

		// BIT 6, [HL]
		case 0x76: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 6);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 6, A
		case 0x77:
			bit8(cpu, &cpu->A, 6);
			break;

		// BIT 7, B
		case 0x78:
			bit8(cpu, &cpu->B, 7);
			break;

		// BIT 7, C
		case 0x79:
			bit8(cpu, &cpu->C, 7);
			break;

		// BIT 7, D
		case 0x7A:
			bit8(cpu, &cpu->D, 7);
			break;

		// BIT 7, E
		case 0x7B:
			bit8(cpu, &cpu->E, 7);
			break;

		// BIT 7, H
		case 0x7C:
			bit8(cpu, &cpu->H, 7);
			break;

		// BIT 7, L
		case 0x7D:
			bit8(cpu, &cpu->L, 7);
			break;

		// BIT 7, [HL]
		case 0x7E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			bit8(cpu, &value, 7);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// BIT 7, A
		case 0x7F:
			bit8(cpu, &cpu->A, 7);
			break;

		// RES 0, B
		case 0x80:
			res8(cpu, &cpu->B, 0);
			break;

		// RES 0, C
		case 0x81:
			res8(cpu, &cpu->C, 0);
			break;

		// RES 0, D
		case 0x82:
			res8(cpu, &cpu->D, 0);
			break;

		// RES 0, E
		case 0x83:
			res8(cpu, &cpu->E, 0);
			break;

		// RES 0, H
		case 0x84:
			res8(cpu, &cpu->H, 0);
			break;

		// RES 0, L
		case 0x85:
			res8(cpu, &cpu->L, 0);
			break;

		// RES 0, [HL]
		case 0x86: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 0);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 0, A
		case 0x87:
			res8(cpu, &cpu->A, 0);
			break;

		// RES 1, B
		case 0x88:
			res8(cpu, &cpu->B, 1);
			break;

		// RES 1, C
		case 0x89:
			res8(cpu, &cpu->C, 1);
			break;

		// RES 1, D
		case 0x8A:
			res8(cpu, &cpu->D, 1);
			break;

		// RES 1, E
		case 0x8B:
			res8(cpu, &cpu->E, 1);
			break;

		// RES 1, H
		case 0x8C:
			res8(cpu, &cpu->H, 1);
			break;

		// RES 1, L
		case 0x8D:
			res8(cpu, &cpu->L, 1);
			break;

		// RES 1, [HL]
		case 0x8E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 1);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 1, A
		case 0x8F:
			res8(cpu, &cpu->A, 1);
			break;

		// RES 2, B
		case 0x90:
			res8(cpu, &cpu->B, 2);
			break;

		// RES 2, C
		case 0x91:
			res8(cpu, &cpu->C, 2);
			break;

		// RES 2, D
		case 0x92:
			res8(cpu, &cpu->D, 2);
			break;

		// RES 2, E
		case 0x93:
			res8(cpu, &cpu->E, 2);
			break;

		// RES 2, H
		case 0x94:
			res8(cpu, &cpu->H, 2);
			break;

		// RES 2, L
		case 0x95:
			res8(cpu, &cpu->L, 2);
			break;

		// RES 2, [HL]
		case 0x96: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 2);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 2, A
		case 0x97:
			res8(cpu, &cpu->A, 2);
			break;

		// RES 3, B
		case 0x98:
			res8(cpu, &cpu->B, 3);
			break;

		// RES 3, C
		case 0x99:
			res8(cpu, &cpu->C, 3);
			break;

		// RES 3, D
		case 0x9A:
			res8(cpu, &cpu->D, 3);
			break;

		// RES 3, E
		case 0x9B:
			res8(cpu, &cpu->E, 3);
			break;

		// RES 3, H
		case 0x9C:
			res8(cpu, &cpu->H, 3);
			break;

		// RES 3, L
		case 0x9D:
			res8(cpu, &cpu->L, 3);
			break;

		// RES 3, [HL]
		case 0x9E: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 3);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 3, A
		case 0x9F:
			res8(cpu, &cpu->A, 3);
			break;

		// RES 4, B
		case 0xA0:
			res8(cpu, &cpu->B, 4);
			break;

		// RES 4, C
		case 0xA1:
			res8(cpu, &cpu->C, 4);
			break;

		// RES 4, D
		case 0xA2:
			res8(cpu, &cpu->D, 4);
			break;

		// RES 4, E
		case 0xA3:
			res8(cpu, &cpu->E, 4);
			break;

		// RES 4, H
		case 0xA4:
			res8(cpu, &cpu->H, 4);
			break;

		// RES 4, L
		case 0xA5:
			res8(cpu, &cpu->L, 4);
			break;

		// RES 4, [HL]
		case 0xA6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 4);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 4, A
		case 0xA7:
			res8(cpu, &cpu->A, 4);
			break;

		// RES 5, B
		case 0xA8:
			res8(cpu, &cpu->B, 5);
			break;

		// RES 5, C
		case 0xA9:
			res8(cpu, &cpu->C, 5);
			break;

		// RES 5, D
		case 0xAA:
			res8(cpu, &cpu->D, 5);
			break;

		// RES 5, E
		case 0xAB:
			res8(cpu, &cpu->E, 5);
			break;

		// RES 5, H
		case 0xAC:
			res8(cpu, &cpu->H, 5);
			break;

		// RES 5, L
		case 0xAD:
			res8(cpu, &cpu->L, 5);
			break;

		// RES 5, [HL]
		case 0xAE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 5);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 5, A
		case 0xAF:
			res8(cpu, &cpu->A, 5);
			break;

		// RES 6, B
		case 0xB0:
			res8(cpu, &cpu->B, 6);
			break;

		// RES 6, C
		case 0xB1:
			res8(cpu, &cpu->C, 6);
			break;

		// RES 6, D
		case 0xB2:
			res8(cpu, &cpu->D, 6);
			break;

		// RES 6, E
		case 0xB3:
			res8(cpu, &cpu->E, 6);
			break;

		// RES 6, H
		case 0xB4:
			res8(cpu, &cpu->H, 6);
			break;

		// RES 6, L
		case 0xB5:
			res8(cpu, &cpu->L, 6);
			break;

		// RES 6, [HL]
		case 0xB6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 6);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 6, A
		case 0xB7:
			res8(cpu, &cpu->A, 6);
			break;

		// RES 7, B
		case 0xB8:
			res8(cpu, &cpu->B, 7);
			break;

		// RES 7, C
		case 0xB9:
			res8(cpu, &cpu->C, 7);
			break;

		// RES 7, D
		case 0xBA:
			res8(cpu, &cpu->D, 7);
			break;

		// RES 7, E
		case 0xBB:
			res8(cpu, &cpu->E, 7);
			break;

		// RES 7, H
		case 0xBC:
			res8(cpu, &cpu->H, 7);
			break;

		// RES 7, L
		case 0xBD:
			res8(cpu, &cpu->L, 7);
			break;

		// RES 7, [HL]
		case 0xBE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			res8(cpu, &value, 7);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// RES 7, A
		case 0xBF:
			res8(cpu, &cpu->A, 7);
			break;

		// SET 0, B
		case 0xC0:
			set8(cpu, &cpu->B, 0);
			break;

		// SET 0, C
		case 0xC1:
			set8(cpu, &cpu->C, 0);
			break;

		// SET 0, D
		case 0xC2:
			set8(cpu, &cpu->D, 0);
			break;

		// SET 0, E
		case 0xC3:
			set8(cpu, &cpu->E, 0);
			break;

		// SET 0, H
		case 0xC4:
			set8(cpu, &cpu->H, 0);
			break;

		// SET 0, L
		case 0xC5:
			set8(cpu, &cpu->L, 0);
			break;

		// SET 0, [HL]
		case 0xC6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 0);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 0, A
		case 0xC7:
			set8(cpu, &cpu->A, 0);
			break;

		// SET 1, B
		case 0xC8:
			set8(cpu, &cpu->B, 1);
			break;

		// SET 1, C
		case 0xC9:
			set8(cpu, &cpu->C, 1);
			break;

		// SET 1, D
		case 0xCA:
			set8(cpu, &cpu->D, 1);
			break;

		// SET 1, E
		case 0xCB:
			set8(cpu, &cpu->E, 1);
			break;

		// SET 1, H
		case 0xCC:
			set8(cpu, &cpu->H, 1);
			break;

		// SET 1, L
		case 0xCD:
			set8(cpu, &cpu->L, 1);
			break;

		// SET 1, [HL]
		case 0xCE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 1);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 1, A
		case 0xCF:
			set8(cpu, &cpu->A, 1);
			break;

		// SET 2, B
		case 0xD0:
			set8(cpu, &cpu->B, 2);
			break;

		// SET 2, C
		case 0xD1:
			set8(cpu, &cpu->C, 2);
			break;

		// SET 2, D
		case 0xD2:
			set8(cpu, &cpu->D, 2);
			break;

		// SET 2, E
		case 0xD3:
			set8(cpu, &cpu->E, 2);
			break;

		// SET 2, H
		case 0xD4:
			set8(cpu, &cpu->H, 2);
			break;

		// SET 2, L
		case 0xD5:
			set8(cpu, &cpu->L, 2);
			break;

		// SET 2, [HL]
		case 0xD6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 2);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 2, A
		case 0xD7:
			set8(cpu, &cpu->A, 2);
			break;

		// SET 3, B
		case 0xD8:
			set8(cpu, &cpu->B, 3);
			break;

		// SET 3, C
		case 0xD9:
			set8(cpu, &cpu->C, 3);
			break;

		// SET 3, D
		case 0xDA:
			set8(cpu, &cpu->D, 3);
			break;

		// SET 3, E
		case 0xDB:
			set8(cpu, &cpu->E, 3);
			break;

		// SET 3, H
		case 0xDC:
			set8(cpu, &cpu->H, 3);
			break;

		// SET 3, L
		case 0xDD:
			set8(cpu, &cpu->L, 3);
			break;

		// SET 3, [HL]
		case 0xDE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 3);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 3, A
		case 0xDF:
			set8(cpu, &cpu->A, 3);
			break;

		// SET 4, B
		case 0xE0:
			set8(cpu, &cpu->B, 4);
			break;

		// SET 4, C
		case 0xE1:
			set8(cpu, &cpu->C, 4);
			break;

		// SET 4, D
		case 0xE2:
			set8(cpu, &cpu->D, 4);
			break;

		// SET 4, E
		case 0xE3:
			set8(cpu, &cpu->E, 4);
			break;

		// SET 4, H
		case 0xE4:
			set8(cpu, &cpu->H, 4);
			break;

		// SET 4, L
		case 0xE5:
			set8(cpu, &cpu->L, 4);
			break;

		// SET 4, [HL]
		case 0xE6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 4);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 4, A
		case 0xE7:
			set8(cpu, &cpu->A, 4);
			break;

		// SET 5, B
		case 0xE8:
			set8(cpu, &cpu->B, 5);
			break;

		// SET 5, C
		case 0xE9:
			set8(cpu, &cpu->C, 5);
			break;

		// SET 5, D
		case 0xEA:
			set8(cpu, &cpu->D, 5);
			break;

		// SET 5, E
		case 0xEB:
			set8(cpu, &cpu->E, 5);
			break;

		// SET 5, H
		case 0xEC:
			set8(cpu, &cpu->H, 5);
			break;

		// SET 5, L
		case 0xED:
			set8(cpu, &cpu->L, 5);
			break;

		// SET 5, [HL]
		case 0xEE: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 5);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 5, A
		case 0xEF:
			set8(cpu, &cpu->A, 5);
			break;

		// SET 6, B
		case 0xF0:
			set8(cpu, &cpu->B, 6);
			break;

		// SET 6, C
		case 0xF1:
			set8(cpu, &cpu->C, 6);
			break;

		// SET 6, D
		case 0xF2:
			set8(cpu, &cpu->D, 6);
			break;

		// SET 6, E
		case 0xF3:
			set8(cpu, &cpu->E, 6);
			break;

		// SET 6, H
		case 0xF4:
			set8(cpu, &cpu->H, 6);
			break;

		// SET 6, L
		case 0xF5:
			set8(cpu, &cpu->L, 6);
			break;

		// SET 6, [HL]
		case 0xF6: {
			uint8_t value =mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 6);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 6, A
		case 0xF7:
			set8(cpu, &cpu->A, 6);
			break;

		// SET 7, B
		case 0xF8:
			set8(cpu, &cpu->B, 7);
			break;

		// SET 7, C
		case 0xF9:
			set8(cpu, &cpu->C, 7);
			break;

		// SET 7, D
		case 0xFA:
			set8(cpu, &cpu->D, 7);
			break;

		// SET 7, E
		case 0xFB:
			set8(cpu, &cpu->E, 7);
			break;

		// SET 7, H
		case 0xFC:
			set8(cpu, &cpu->H, 7);
			break;

		// SET 7, L
		case 0xFD:
			set8(cpu, &cpu->L, 7);
			break;

		// SET 7, [HL]
		case 0xFE: {
			uint8_t value = mmu_read_byte(cpu->mmu, cpu->HL);
			set8(cpu, &value, 7);
			mmu_write_byte(cpu->mmu,cpu->HL, value);
			break;
		}

		// SET 7, A
		case 0xFF:
			set8(cpu, &cpu->A, 7);
			break;
	}
}

bool cpu_handle_interrupts(Cpu *cpu) {

	uint8_t interrupt_enable = mmu_read_byte(cpu->mmu, 0xFFFF);
	uint8_t interrupt_flag = mmu_read_byte(cpu->mmu, 0xFF0F);

	if (interrupt_flag & interrupt_enable) {
		cpu->halt = false;
	}

	// Interrupt Master Enable is disabled
	if (!cpu->IME) {
		return false;
	}

	// Order matters
	if (interrupt_enable & interrupt_flag & VBLANK) {
		mmu_write_byte(cpu->mmu, 0xFF0F, interrupt_flag & ~VBLANK);
		cpu->IME = false;
		cpu->last_cycles = 20;
		call_imm(cpu, VBLANK_HANDLER);
		return true;
	}

	if (interrupt_enable & interrupt_flag & LCD_STAT) {
		mmu_write_byte(cpu->mmu, 0xFF0F, interrupt_flag & ~LCD_STAT);
		cpu->IME = false;
		cpu->last_cycles = 20;
		call_imm(cpu, LCD_STAT_HANDLER);
		return true;
	}

	if (interrupt_enable & interrupt_flag & TIMER) {
		mmu_write_byte(cpu->mmu, 0xFF0F, interrupt_flag & ~TIMER);
		cpu->IME = false;
		cpu->last_cycles = 20;
		call_imm(cpu, TIMER_HANDLER);
		return true;
	}

	if (interrupt_enable & interrupt_flag & SERIAL) {
		mmu_write_byte(cpu->mmu, 0xFF0F, interrupt_flag & ~SERIAL);
		cpu->IME = false;
		cpu->last_cycles = 20;
		call_imm(cpu, SERIAL_HANDLER);
		return true;
	}

	if (interrupt_enable & interrupt_flag & JOYPAD) {
		mmu_write_byte(cpu->mmu, 0xFF0F, interrupt_flag & ~JOYPAD);
		cpu->IME = false;
		cpu->last_cycles = 20;
		call_imm(cpu, JOYPAD_HANDLER);
		return true;
	}

	return false;
}
