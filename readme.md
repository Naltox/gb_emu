Simple GameBoy 

Simple GameBoy emulator i wrote for educational purposes and fun.
Its not complete and its not a good emulator, but it runs Tetris and its enough for me.
Its written in C and uses SDL2 for graphics.

Passes all CPU tests from https://github.com/adtennant/GameboyCPUTests

Passes all CPU test from https://github.com/retrio/gb-test-roms

- does not support sound
- does not support memory bank controllers (MBCs)
- PPU is not complete, only renders background and 8*8 tiles, does not support X,Y flips, priority, etc.


```
Usage:
./gb -b bootrom.bin -f tetris.gb

Options:
-b, --bootrom    Path to DMG boot ROM (256 bytes). Optional.
-f, --fast       Run without FPS limit (no delay, maximum speed).
-v, --show-fps   Print FPS to stdout every 0.1 s.

Arguments:
ROM_FILE         Path to a .gb ROM. Optional.

At least one of ROM_FILE or -b BOOTROM is required.
```