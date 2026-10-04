# Práctica 1 - línea base secuencial
#   make          -> matmul_00, matmul_02, matmul_03, hello_omp
#   make asm      -> matmul_03.s (buscar vfmadd / vmulpd)
#   make clean

CC      := gcc
CFLAGS  := -Wall -Wextra

BINS := matmul_00 matmul_02 matmul_03 hello_omp

all: $(BINS)

matmul_00: matmul.c
	$(CC) $(CFLAGS) -O0 $< -o $@

matmul_02: matmul.c
	$(CC) $(CFLAGS) -O2 $< -o $@

matmul_03: matmul.c
	$(CC) $(CFLAGS) -O3 -march=native $< -o $@

hello_omp: hello_omp.c
	$(CC) $(CFLAGS) -O2 -fopenmp $< -o $@

asm: matmul_03.s

matmul_03.s: matmul.c
	$(CC) $(CFLAGS) -O3 -march=native -S $< -o $@

clean:
	rm -f $(BINS) matmul_03.s

.PHONY: all asm clean
