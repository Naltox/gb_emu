#include "../cpu.h"
#include "json/cJSON.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../mmu.h"

int run_test(char *file_name) {
	FILE *file = fopen(file_name, "r");
	if (file == NULL) {
		printf("Failed to open test file\n");
		return 1;
	}

	fseek(file, 0, SEEK_END);
	long file_size = ftell(file);
	fseek(file, 0, SEEK_SET);

	char *file_content = (char *)malloc(file_size + 1);
	fread(file_content, 1, file_size, file);
	file_content[file_size] = '\0';
	fclose(file);

	cJSON *json = cJSON_Parse(file_content);
	if (json == NULL) {
		printf("Failed to parse JSON\n");
		return 1;
	}

	int tests_count = cJSON_GetArraySize(json);

	for (int i = 0; i < tests_count; i++) {
		cJSON *test = cJSON_GetArrayItem(json, i);

		cJSON *initial = cJSON_GetObjectItem(test, "initial");
		cJSON *final = cJSON_GetObjectItem(test, "final");

		Mmu mmu;
		mmu_init(&mmu);

		Cpu cpu;
		cpu_init(&cpu);
		cpu_bind_to_bus(&cpu, &mmu);

		
		cJSON *a = cJSON_GetObjectItem(initial, "a");
		cpu.A = a->valueint;
		cJSON *b = cJSON_GetObjectItem(initial, "b");
		cpu.B = b->valueint;
		cJSON *c = cJSON_GetObjectItem(initial, "c");
		cpu.C = c->valueint;
		cJSON *d = cJSON_GetObjectItem(initial, "d");
		cpu.D = d->valueint;
		cJSON *e = cJSON_GetObjectItem(initial, "e");
		cpu.E = e->valueint;
		cJSON *f = cJSON_GetObjectItem(initial, "f");
		cpu.F = f->valueint;
		cJSON *h = cJSON_GetObjectItem(initial, "h");
		cpu.H = h->valueint;
		cJSON *l = cJSON_GetObjectItem(initial, "l");
		cpu.L = l->valueint;
		cJSON *pc = cJSON_GetObjectItem(initial, "pc");
		cpu.PC = pc->valueint;
		cJSON *sp = cJSON_GetObjectItem(initial, "sp");
		cpu.SP = sp->valueint;

		// set memory
		cJSON *ram = cJSON_GetObjectItem(initial, "ram");
		for (int j = 0; j < cJSON_GetArraySize(ram); j++) {
			cJSON *ram_item = cJSON_GetArrayItem(ram, j);
			cJSON *ram_item_address = cJSON_GetArrayItem(ram_item, 0);
			cJSON *ram_item_value = cJSON_GetArrayItem(ram_item, 1);

			mmu_write_byte(&mmu, ram_item_address->valueint, ram_item_value->valueint);
		}

		// execute instructions
		uint8_t opcode = mmu_read_byte(&mmu, cpu.PC - 1);
		cpu_execute_opcode(&cpu, opcode);
		cpu.PC++;

		cJSON *final_a = cJSON_GetObjectItem(final, "a");
		if (cpu.A != final_a->valueint) {
			printf("A is not correct, expected %d, got %d\n", final_a->valueint, cpu.A);
			return 1;
		}
		cJSON *final_b = cJSON_GetObjectItem(final, "b");
		if (cpu.B != final_b->valueint) {
			printf("B is not correct, expected %d, got %d\n", final_b->valueint, cpu.B);
			return 1;
		}
		cJSON *final_c = cJSON_GetObjectItem(final, "c");
		if (cpu.C != final_c->valueint) {
			printf("C is not correct, expected %d, got %d\n", final_c->valueint, cpu.C);
			return 1;
		}
		cJSON *final_d = cJSON_GetObjectItem(final, "d");
		if (cpu.D != final_d->valueint) {
			printf("D is not correct, expected %d, got %d\n", final_d->valueint, cpu.D);
			return 1;
		}
		cJSON *final_e = cJSON_GetObjectItem(final, "e");
		if (cpu.E != final_e->valueint) {
			printf("E is not correct, expected %d, got %d\n", final_e->valueint, cpu.E);
			return 1;
		}
		cJSON *final_f = cJSON_GetObjectItem(final, "f");
		if (cpu.F != final_f->valueint) {
			printf("F is not correct, expected %d, got %d\n", final_f->valueint, cpu.F);
			return 1;
		}
		cJSON *final_h = cJSON_GetObjectItem(final, "h");
		if (cpu.H != final_h->valueint) {
			printf("H is not correct, expected %d, got %d\n", final_h->valueint, cpu.H);
			return 1;
		}
		cJSON *final_l = cJSON_GetObjectItem(final, "l");
		if (cpu.L != final_l->valueint) {
			printf("L is not correct, expected %d, got %d\n", final_l->valueint, cpu.L);
			return 1;
		}
		cJSON *final_pc = cJSON_GetObjectItem(final, "pc");
		if (cpu.PC != final_pc->valueint) {
			printf("PC is not correct, expected %d, got %d\n", final_pc->valueint, cpu.PC);
			return 1;
		}
		cJSON *final_sp = cJSON_GetObjectItem(final, "sp");
		if (cpu.SP != final_sp->valueint) {
			printf("SP is not correct, expected %d, got %d\n", final_sp->valueint, cpu.SP);
			return 1;
		}
		cJSON *final_ram = cJSON_GetObjectItem(final, "ram");
		for (int j = 0; j < cJSON_GetArraySize(final_ram); j++) {
			cJSON *final_ram_item = cJSON_GetArrayItem(final_ram, j);
			cJSON *final_ram_item_address = cJSON_GetArrayItem(final_ram_item, 0);
			cJSON *final_ram_item_value = cJSON_GetArrayItem(final_ram_item, 1);
			// if (cpu.memory[final_ram_item_address->valueint] != final_ram_item_value->valueint) {
			if (mmu_read_byte(&mmu, final_ram_item_address->valueint) != final_ram_item_value->valueint) {
				printf("RAM is not correct, expected %d, got %d\n", final_ram_item_value->valueint,
					//    cpu.memory[final_ram_item_address->valueint]);
					   mmu_read_byte(&mmu, final_ram_item_address->valueint));
				return 1;
			}
		}

		
	}
	return 0;
}

int main(int argc, char *argv[]) {
	if (argc < 2) {
		printf("Usage: %s <path_to_tests>\n", argv[0]);
		return 1;
	}

	const char *tests_dir = argv[1];

	// constant list of test files
	char *test_files[] = {
		"01.json",
		"02.json",
		"03.json",
		"04.json",
		"05.json",
		"06.json",
		"07.json",
		"08.json",
		"09.json",
		"0A.json",
		"0B.json",
		"0C.json",
		"0D.json",
		"0E.json",
		"0F.json",
		// "10.json", // STOP
		"11.json",
		"12.json",
		"13.json",
		"14.json",
		"15.json",
		"16.json",
		"17.json",
		"18.json",
		"19.json",
		"1A.json",
		"1B.json",
		"1C.json",
		"1D.json",
		"1E.json",
		"1F.json",
		"20.json",
		"21.json",
		"22.json",
		"23.json",
		"24.json",
		"25.json",
		"26.json",
		"27.json",
		"28.json",
		"29.json",
		"2A.json",
		"2B.json",
		"2C.json",
		"2D.json",
		"2E.json",
		"2F.json",
		"30.json",
		"31.json",
		"32.json",
		"33.json",
		"34.json",
		"35.json",
		"36.json",
		"37.json",
		"38.json",
		"39.json",
		"3A.json",
		"3B.json",
		"3C.json",
		"3D.json",
		"3E.json",
		"3F.json",
		"40.json",
		"41.json",
		"42.json",
		"43.json",
		"44.json",
		"45.json",
		"46.json",
		"47.json",
		"48.json",
		"49.json",
		"4A.json",
		"4B.json",
		"4C.json",
		"4D.json",
		"4E.json",
		"4F.json",
		"50.json",
		"51.json",
		"52.json",
		"53.json",
		"54.json",
		"55.json",
		"56.json",
		"57.json",
		"58.json",
		"59.json",
		"5A.json",
		"5B.json",
		"5C.json",
		"5D.json",
		"5E.json",
		"5F.json",
		"60.json",
		"61.json",
		"62.json",
		"63.json",
		"64.json",
		"65.json",
		"66.json",
		"67.json",
		"68.json",
		"69.json",
		"6A.json",
		"6B.json",
		"6C.json",
		"6D.json",
		"6E.json",
		"6F.json",
		"70.json",
		"71.json",
		"72.json",
		"73.json",
		"74.json",
		"75.json",
		// "76.json", // HALT
		"77.json",
		"78.json",
		"79.json",
		"7A.json",
		"7B.json",
		"7C.json",
		"7D.json",
		"7E.json",
		"7F.json",
		"80.json",
		"81.json",
		"82.json",
		"83.json",
		"84.json",
		"85.json",
		"86.json",
		"87.json",
		"88.json",
		"89.json",
		"8A.json",
		"8B.json",
		"8C.json",
		"8D.json",
		"8E.json",
		"8F.json",
		"90.json",
		"91.json",
		"92.json",
		"93.json",
		"94.json",
		"95.json",
		"96.json",
		"97.json",
		"98.json",
		"99.json",
		"9A.json",
		"9B.json",
		"9C.json",
		"9D.json",
		"9E.json",
		"9F.json",
		"A0.json",
		"A1.json",
		"A2.json",
		"A3.json",
		"A4.json",
		"A5.json",
		"A6.json",
		"A7.json",
		"A8.json",
		"A9.json",
		"AA.json",
		"AB.json",
		"AC.json",
		"AD.json",
		"AE.json",
		"AF.json",
		"B0.json",
		"B1.json",
		"B2.json",
		"B3.json",
		"B4.json",
		"B5.json",
		"B6.json",
		"B7.json",
		"B8.json",
		"B9.json",
		"BA.json",
		"BB.json",
		"BC.json",
		"BD.json",
		"BE.json",
		"BF.json",
		"C0.json",
		"C1.json",
		"C2.json",
		"C3.json",
		"C4.json",
		"C5.json",
		"C6.json",
		"C7.json",
		"C8.json",
		"C9.json",
		"CA.json",
		"CB.json", // PREFIX
		"CC.json",
		"CD.json",
		"CE.json",
		"CF.json",
		"D0.json",
		"D1.json",
		"D2.json",
		// "D3.json", // UNUSED
		"D4.json",
		"D5.json",
		"D6.json",
		"D7.json",
		"D8.json",
		"D9.json",
		"DA.json",
		// "DB.json", // UNUSED
		"DC.json",
		// "DD.json", // UNUSED
		"DE.json",
		"DF.json",
		"E0.json",
		"E1.json",
		"E2.json",
		// "E3.json" // UNUSED
		// "E4.json", // UNUSED
		"E5.json",
		"E6.json",
		"E7.json",
		"E8.json",
		"E9.json",
		"EA.json",
		// "EB.json", // UNUSED
		// "EC.json" // UNUSED
		// "ED.json" // UNUSED
		"EE.json",
		"EF.json",
		"F0.json",
		"F1.json",
		"F2.json",
		// "F3.json",
		// "F4.json",
		"F5.json",
		"F6.json",
		"F7.json",
		"F8.json",
		"F9.json",
		"FA.json",
		// "FB.json",
		// "FC.json", // UNUSED
		// "FD.json", // UNUSED
		"FE.json",
		"FF.json",
	};

	for (int i = 0; i < sizeof(test_files) / sizeof(test_files[0]); i++) {
		size_t path_len = strlen(tests_dir) + 1 + strlen(test_files[i]) + 1;
		char *full_path = (char *)malloc(path_len);
		snprintf(full_path, path_len, "%s/%s", tests_dir, test_files[i]);

		int result = run_test(full_path);
		if (result == 0) {
			printf("Test %s passed\n", test_files[i]);
		} else {
			printf("Test %s FAILED\n", test_files[i]);
		}
	}

	return 0;
}