gcc -O3 ./json/cJSON.c ../cpu.c ./mmu.c ./main.c -o cpu_tests 
./cpu_tests "$@"
rm cpu_tests