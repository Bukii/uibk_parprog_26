#include <stdio.h>
#include <stdlib.h>
#include <omp.h>

int main(int argc, char** argv) {

    int N = 1000;

    // CHANGED: accept an optional 2nd argument "mode" that selects how the matrix is
    // initialized (see below), so both cases can be benchmarked with the same binary.
    if (argc < 2 || argc > 3) {
        printf("Usage: %s <N> [mode]\n", argv[0]);
        printf("  mode 0 (default): parallel init  (first touch aligned with compute)\n");
        printf("  mode 1:           sequential init (all pages end up on the NUMA node of the main thread)\n");
        return EXIT_FAILURE;
    }

    N = atoi(argv[1]);
    // CHANGED: seq_init = 0 -> parallel init (first touch by the threads that later use the data)
    //          seq_init = 1 -> sequential init (main thread touches everything first, so all
    //                          pages are placed on the NUMA node of the main thread)
    int seq_init = (argc == 3) ? atoi(argv[2]) : 0;
    // CHANGED: print the thread count and mode so the output of each run is self-describing.
    printf("Threads: %d, N: %d, init: %s\n", omp_get_max_threads(), N,
           seq_init ? "sequential (no first touch benefit)" : "parallel (first touch)");

    long long **matrix;
    double start_time, end_time;

    // Allocate memory for the 2D array
    start_time = omp_get_wtime();
    matrix = (long long **)malloc(N * sizeof(long long *));
    for (int i = 0; i < N; i++) {
        matrix[i] = (long long *)malloc(N * sizeof(long long));
    }
    end_time = omp_get_wtime();
    printf("Memory allocation time: %f seconds\n", end_time - start_time);

    // Initialize the matrix (first touch happens here).
    // Same static schedule as the compute loop -> each thread touches the rows it later uses.
    start_time = omp_get_wtime();
    // CHANGED: the init loop is the place where first touch happens (malloc only reserves
    // virtual memory; a page is mapped to a NUMA node when it is first written).
    // - schedule(static): rows are split into fixed contiguous chunks, one per thread,
    //   the same way as in the compute loop below -> thread t touches the rows it will read later.
    // - if(!seq_init): when seq_init is set, the region runs with a single thread (the main
    //   thread), which reproduces the "no first touch benefit" case without other code changes.
    #pragma omp parallel for schedule(static) if(!seq_init)
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            matrix[i][j] = i + j;
        }
    }
    end_time = omp_get_wtime();
    printf("Matrix initialization time: %f seconds\n", end_time - start_time);

    // Perform a computation on the matrix
    long long sum = 0.0;
    start_time = omp_get_wtime();
    // CHANGED: parallel compute loop. Same static schedule as the init loop, so each thread
    // reads the rows it touched first (local memory). reduction(+:sum) gives each thread a
    // private partial sum that is combined at the end, avoiding a data race on sum.
    #pragma omp parallel for schedule(static) reduction(+:sum)
    for (int i = 0; i < N; i++) {
        for (int j = 0; j < N; j++) {
            sum += matrix[i][j];
        }
    }
    end_time = omp_get_wtime();
    printf("Matrix computation time: %f seconds\n", end_time - start_time);

    printf("Sum of matrix elements: %lld\n", sum);

    // Free the allocated memory
    start_time = omp_get_wtime();
    for (int i = 0; i < N; i++) {
        free(matrix[i]);
    }
    free(matrix);
    end_time = omp_get_wtime();
    printf("Memory deallocation time: %f seconds\n", end_time - start_time);

    return EXIT_SUCCESS;
}
