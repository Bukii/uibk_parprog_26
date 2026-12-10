#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#ifndef TYPE
#define TYPE float
#endif

#define REPETITIONS 1000000L // fixed by the assignment

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <size>\n", argv[0]);
        return EXIT_FAILURE;
    }
    const int size = atoi(argv[1]);
    const long repetitions = REPETITIONS;
    if (size <= 0) {
        fprintf(stderr, "size must be positive\n");
        return EXIT_FAILURE;
    }

    TYPE* a = malloc(size * sizeof(TYPE));
    TYPE* b = malloc(size * sizeof(TYPE));
    TYPE* c = malloc(size * sizeof(TYPE));
    if (!a || !b || !c) return EXIT_FAILURE;

    // constants chosen such that every intermediate value is exactly
    // representable in float (a grows by 0.5 per run, max 5e5 < 2^24)
    for (int i = 0; i < size; ++i) {
        a[i] = 0;
        b[i] = 1;
        c[i] = 0.5;
    }

    double start = now();
    for (long run = 0; run < repetitions; ++run) {
        #pragma omp simd
        for (int i = 0; i < size; ++i) {
            a[i] += b[i] * c[i];
        }
    }
    double end = now();

    // verification: every a[i] must equal repetitions * 0.5
    const TYPE expected = 0.5 * (TYPE)repetitions;
    int errors = 0;
    double sum = 0.0;
    for (int i = 0; i < size; ++i) {
        if (a[i] != expected) ++errors;
        sum += a[i];
    }

    printf("size=%d reps=%ld time=%.6f s checksum=%.1f expected=%.1f %s\n", size,
           repetitions, end - start, sum, (double)expected * size,
           errors ? "FAILED" : "OK");

    free(a);
    free(b);
    free(c);
    return errors ? EXIT_FAILURE : EXIT_SUCCESS;
}
