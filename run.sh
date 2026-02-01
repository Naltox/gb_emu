clang -O3  -std=c17 -Wall -Werror -I/opt/homebrew/include -L/opt/homebrew/lib -lSDL2 ./src/cpu.c ./src/rom.c ./src/mmu.c ./src/ppu.c ./src/joypad.c ./src/timer.c ./src/main.c -o gb
./gb "$@"
rm gb