CC = gcc
CFLAGS = -std=gnu11 -Wall -Werror -Wextra

BINS = vecmadd_seq vecmadd_omp vecmadd_seq_double vecmadd_omp_double

.PHONY: all
all: $(BINS)

.PHONY: clean
clean:
	$(RM) $(BINS)

# sequential reference: pragma ignored (no -fopenmp-simd), -O1 only
vecmadd_seq: vecmadd.c
	$(CC) $(CFLAGS) -Wno-unknown-pragmas -O1 -o $@ $<

# OpenMP-vectorized: no thread parallelism, no auto-vectorization flag
vecmadd_omp: vecmadd.c
	$(CC) $(CFLAGS) -O1 -fopenmp-simd -fopt-info-vec -o $@ $<

vecmadd_seq_double: vecmadd.c
	$(CC) $(CFLAGS) -Wno-unknown-pragmas -O1 -DTYPE=double -o $@ $<

vecmadd_omp_double: vecmadd.c
	$(CC) $(CFLAGS) -O1 -fopenmp-simd -DTYPE=double -fopt-info-vec -o $@ $<
