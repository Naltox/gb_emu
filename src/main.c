#include "cpu.h"
#include "joypad.h"
#include "mmu.h"
#include "ppu.h"
#include "rom.h"
#include "timer.h"
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BOOTROM_SIZE 256
#define SCREEN_W 160
#define SCREEN_H 144
#define SCALE 4

bool limit_fps = true;
bool show_fps = false;
const char *rom_path = NULL;
const char *bootrom_path = NULL;

typedef struct {
	SDL_Window *window;
	SDL_Renderer *renderer;
	SDL_Texture *texture;
} SdlContext;

static void print_usage(const char *prog) {
	printf("Usage: %s [OPTIONS] [-b BOOTROM] [ROM_FILE]\n\n", prog);
	printf("Game Boy (DMG) emulator.\n\n");
	printf("Options:\n");
	printf("  -h, --help       Show this help and exit.\n");
	printf("  -b, --bootrom    Path to DMG boot ROM (256 bytes). Optional.\n");
	printf("  -f, --fast       Run without FPS limit (no delay, maximum speed).\n");
	printf("                   By default, emulator is capped at 60 FPS.\n");
	printf("  -v, --show-fps   Print FPS to stdout every 0.1 s.\n\n");
	printf("Arguments:\n");
	printf("  ROM_FILE         Path to a .gb ROM. Optional.\n\n");
	printf("  At least one of ROM_FILE or -b BOOTROM is required.\n");
	printf("Controls: Arrow keys, Z (A), X (B), Enter (Start), Space (Select).\n");
}

static void parse_arguments(int argc, char *argv[]) {
	const char *prog = argc > 0 ? argv[0] : "gbc";
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
			print_usage(prog);
			exit(0);
		}
		if (strcmp(argv[i], "-f") == 0 || strcmp(argv[i], "--fast") == 0) {
			limit_fps = false;
			continue;
		}
		if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--show-fps") == 0) {
			show_fps = true;
			continue;
		}
		if (strcmp(argv[i], "-b") == 0 || strcmp(argv[i], "--bootrom") == 0) {
			i++;
			if (i >= argc) {
				fprintf(stderr, "Missing argument for -b/--bootrom\n");
				print_usage(prog);
				exit(1);
			}
			bootrom_path = argv[i];
			continue;
		}
		if (rom_path != NULL) {
			fprintf(stderr, "Only one ROM file allowed.\n");
			print_usage(prog);
			exit(1);
		}
		rom_path = argv[i];
	}
	if (rom_path == NULL && bootrom_path == NULL) {
		fprintf(stderr, "At least one of ROM_FILE or -b BOOTROM is required.\n");
		print_usage(prog);
		exit(1);
	}
}

static bool sdl_setup(SdlContext *ctx) {
	if (SDL_Init(SDL_INIT_VIDEO) < 0) {
		fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
		return false;
	}
	ctx->window = SDL_CreateWindow("Game Boy", SDL_WINDOWPOS_UNDEFINED,
		SDL_WINDOWPOS_UNDEFINED, SCREEN_W * SCALE, SCREEN_H * SCALE, SDL_WINDOW_SHOWN);
	if (ctx->window == NULL) {
		fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
		SDL_Quit();
		return false;
	}
	ctx->renderer = SDL_CreateRenderer(ctx->window, -1, SDL_RENDERER_ACCELERATED);
	if (ctx->renderer == NULL) {
		fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
		SDL_DestroyWindow(ctx->window);
		SDL_Quit();
		return false;
	}
	SDL_RenderSetLogicalSize(ctx->renderer, SCREEN_W, SCREEN_H);
	ctx->texture = SDL_CreateTexture(ctx->renderer, SDL_PIXELFORMAT_RGBA8888,
		SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H);
	if (ctx->texture == NULL) {
		fprintf(stderr, "Texture creation failed: %s\n", SDL_GetError());
		SDL_DestroyRenderer(ctx->renderer);
		SDL_DestroyWindow(ctx->window);
		SDL_Quit();
		return false;
	}
	return true;
}

static void sdl_teardown(SdlContext *ctx) {
	if (ctx->texture != NULL) {
		SDL_DestroyTexture(ctx->texture);
		ctx->texture = NULL;
	}
	if (ctx->renderer != NULL) {
		SDL_DestroyRenderer(ctx->renderer);
		ctx->renderer = NULL;
	}
	if (ctx->window != NULL) {
		SDL_DestroyWindow(ctx->window);
		ctx->window = NULL;
	}
	SDL_Quit();
}

static bool load_bootrom(Mmu *mmu, const char *path, uint8_t **out_buf) {
	*out_buf = NULL;
	if (path == NULL) {
		return true;
	}
	uint8_t *buf = (uint8_t *)malloc(BOOTROM_SIZE);
	if (buf == NULL) {
		fprintf(stderr, "Failed to allocate boot ROM buffer.\n");
		return false;
	}
	FILE *f = fopen(path, "rb");
	if (f == NULL) {
		fprintf(stderr, "Failed to open boot ROM: %s\n", path);
		free(buf);
		return false;
	}
	size_t n = fread(buf, 1, BOOTROM_SIZE, f);
	fclose(f);
	if (n < BOOTROM_SIZE) {
		fprintf(stderr, "Boot ROM file too short (got %zu, need %d bytes).\n", n, BOOTROM_SIZE);
		free(buf);
		return false;
	}
	mmu_set_bootrom(mmu, buf);
	*out_buf = buf;
	printf("Boot ROM loaded: %s\n", path);
	return true;
}

static bool handle_input(SDL_Event *event, Joypad *joypad) {
	if (event->type == SDL_QUIT) {
		return true;
	}
	if (event->type == SDL_KEYDOWN) {
		switch (event->key.keysym.scancode) {
			case SDL_SCANCODE_RIGHT:  joypad_press(joypad, JOYPAD_RIGHT); break;
			case SDL_SCANCODE_LEFT:   joypad_press(joypad, JOYPAD_LEFT); break;
			case SDL_SCANCODE_UP:     joypad_press(joypad, JOYPAD_UP); break;
			case SDL_SCANCODE_DOWN:   joypad_press(joypad, JOYPAD_DOWN); break;
			case SDL_SCANCODE_RETURN: joypad_press(joypad, JOYPAD_START); break;
			case SDL_SCANCODE_SPACE:  joypad_press(joypad, JOYPAD_SELECT); break;
			case SDL_SCANCODE_Z:      joypad_press(joypad, JOYPAD_A); break;
			case SDL_SCANCODE_X:      joypad_press(joypad, JOYPAD_B); break;
			default: break;
		}
	}
	if (event->type == SDL_KEYUP) {
		switch (event->key.keysym.scancode) {
			case SDL_SCANCODE_RIGHT:  joypad_release(joypad, JOYPAD_RIGHT); break;
			case SDL_SCANCODE_LEFT:   joypad_release(joypad, JOYPAD_LEFT); break;
			case SDL_SCANCODE_UP:     joypad_release(joypad, JOYPAD_UP); break;
			case SDL_SCANCODE_DOWN:   joypad_release(joypad, JOYPAD_DOWN); break;
			case SDL_SCANCODE_RETURN: joypad_release(joypad, JOYPAD_START); break;
			case SDL_SCANCODE_SPACE:  joypad_release(joypad, JOYPAD_SELECT); break;
			case SDL_SCANCODE_Z:      joypad_release(joypad, JOYPAD_A); break;
			case SDL_SCANCODE_X:      joypad_release(joypad, JOYPAD_B); break;
			default: break;
		}
	}
	return false;
}

int main(int argc, char *argv[]) {
	parse_arguments(argc, argv);

	/* Game Boy setup */
	Mmu mmu;
	mmu_init(&mmu);

	uint8_t *bootrom_buf = NULL;
	if (!load_bootrom(&mmu, bootrom_path, &bootrom_buf)) {
		return 1;
	}

	Cartridge cartridge;
	rom_init(&cartridge);
	rom_bind_to_bus(&cartridge, &mmu);

	Cpu cpu;
	cpu_init(&cpu);
	cpu_bind_to_bus(&cpu, &mmu);

	Timer timer;
	timer_init(&timer);
	timer_bind_to_bus(&timer, &mmu);

	Ppu ppu;
	ppu_init(&ppu);
	ppu_bind_to_bus(&ppu, &mmu);

	Joypad joypad;
	joypad_init(&joypad);
	joypad_bind_to_bus(&joypad, &mmu);

	if (rom_path != NULL) {
		rom_load(&cartridge, rom_path);
		printf("ROM loaded: %s\n", cartridge.title);
	}

	SdlContext sdl;
	if (!sdl_setup(&sdl)) {
		return 1;
	}
 
	int quit = 0;
	SDL_Event event;
	Uint64 perf_freq = SDL_GetPerformanceFrequency();
	Uint64 last_fps_ticks = SDL_GetPerformanceCounter();
	Uint64 last_frame_ticks = SDL_GetPerformanceCounter();
	int frame_count = 0;
	const double target_frame_sec = 1.0 / 60.0;

	while (!quit) {
		bool interrupt_handled = cpu_handle_interrupts(&cpu);
		if (!interrupt_handled && !cpu.halt) {
			cpu_execute_opcode(&cpu, mmu_read_byte(&mmu, cpu.PC++));
		}

		timer_tick(&timer, cpu.last_cycles);
		ppu_tick(&ppu, cpu.last_cycles);

		if (!ppu.can_render) {
			continue;
		}

		while (SDL_PollEvent(&event)) {
			if (handle_input(&event, &joypad)) {
				quit = 1;
			}
		}

		void *pixels;
		int pitch;
		if (SDL_LockTexture(sdl.texture, NULL, &pixels, &pitch) == 0) {
			memcpy(pixels, ppu.framebuffer, SCREEN_W * SCREEN_H * sizeof(uint32_t));
			SDL_UnlockTexture(sdl.texture);
		}
		SDL_RenderClear(sdl.renderer);
		SDL_RenderCopy(sdl.renderer, sdl.texture, NULL, NULL);
		SDL_RenderPresent(sdl.renderer);

		Uint64 present_ticks = SDL_GetPerformanceCounter();
		if (frame_count == 0) {
			last_fps_ticks = present_ticks;
		}
		frame_count++;
		double elapsed_seconds = (double)(present_ticks - last_fps_ticks) / (double)perf_freq;

		if (elapsed_seconds >= 0.1) {
			if (show_fps) {
				double fps = frame_count / elapsed_seconds;
				printf("FPS: %.2f\n", fps);
				fflush(stdout);
			}
			frame_count = 0;
			last_fps_ticks = present_ticks;
		}

		{
			Uint64 now_ticks = SDL_GetPerformanceCounter();
			double elapsed_sec = (double)(now_ticks - last_frame_ticks) / (double)perf_freq;
			double sleep_sec = target_frame_sec - elapsed_sec;
			if (limit_fps && sleep_sec > 0.001) {
				SDL_Delay((Uint32)(sleep_sec * 1000.0));
			}
			last_frame_ticks = SDL_GetPerformanceCounter();
		}
	}

	sdl_teardown(&sdl);
	free(bootrom_buf);
	return 0;
}
