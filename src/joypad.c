#include "joypad.h"
#include "interrupt.h"

void joypad_init(Joypad *joypad) {
	joypad->buttons_state = 0;
}

// TODO: interrupt
void joypad_press(Joypad *joypad, uint8_t key) {
	joypad->buttons_state |= key;
	interrupt_set_flag(joypad->mmu, JOYPAD);
}

void joypad_release(Joypad *joypad, uint8_t key) {
	joypad->buttons_state &= ~key;
	interrupt_set_flag(joypad->mmu, JOYPAD);
}

uint8_t joypad_io_read_fn(void *udata, uint16_t address) {
	Joypad *joypad = udata;

	// 0xFF00 - Joypad
	if (address == 0xFF00) {
		if ((joypad->select_buttons & joypad->select_dpad) ||
			(!joypad->select_buttons && !joypad->select_dpad)) {
			return 0xCF;
		}

		if (joypad->select_buttons) {
			return (~(joypad->buttons_state >> 4) & 0x0F) | 0x40;
		}

		if (joypad->select_dpad) {
			return ((~(joypad->buttons_state) & 0x0F) | 0x20);
		}

		return 0xCF;
	}

	return 0;
}

void joypad_io_write_fn(void *udata, uint16_t address, uint8_t value) {
	Joypad *joypad = udata;

	// 0xFF00 - Joypad
	// Lower 4 bits are read-only
	if (address == 0xFF00) {

		uint8_t high_nibble = value >> 4;

		joypad->select_dpad = (high_nibble & 1) == 0;
		joypad->select_buttons = (high_nibble & (1 << 1)) == 0;

		return;
	}
}

void joypad_bind_to_bus(Joypad *joypad, Mmu *mmu) {
	joypad->mmu = mmu;
	mmu_register_io(mmu, (IoDevice){
		.start = 0xFF00,
		.end = 0xFF00,
		.read = joypad_io_read_fn,
		.write = joypad_io_write_fn,
		.udata = joypad,
	});
}