// Exercise 2: original vs. parallelized loops
// build: gcc -O2 -fopenmp -o ex2 ex2.c -lm
// run:   OMP_NUM_THREADS=<t> ./ex2 [n] [reps]
#include <math.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double *x, *y, *z, *xr, *yr;
static int n, reps;

static void init(void) {
    for (int i = 0; i < n; i++) {
        x[i] = (i % 97) * 0.5;
        y[i] = (i % 89) * 0.25;
        z[i] = (i % 83) * 0.125;
    }
}

// ---------- a) ----------
static void a_seq(void) {
    double factor = 1;
    for (int i = 0; i < n; i++) {
        x[i] = factor * y[i];
        factor = factor / 2;
    }
}
static void a_par(void) {
#pragma omp parallel
    {
        // induction variable substitution at the start of each thread's block:
        // factor(i) = 2^-i (closed form), then cheap halving inside the block
        int t = omp_get_thread_num(), T = omp_get_num_threads();
        int lo = (long)n * t / T, hi = (long)n * (t + 1) / T;
        double factor = ldexp(1.0, -lo);
        for (int i = lo; i < hi; i++) {
            x[i] = factor * y[i];
            factor = factor / 2;
        }
    }
}

// ---------- b) ----------
static void b_seq(void) {
    for (int i = 1; i < n; i++) {
        x[i] = (x[i] + y[i - 1]) / 2;
        y[i] = y[i] + z[i] * 3;
    }
}
static void b_par(void) {
#pragma omp parallel
    {
#pragma omp for
        for (int i = 1; i < n; i++)
            y[i] = y[i] + z[i] * 3;
        // implicit barrier: x[i] needs y[i-1] from (possibly) another thread
#pragma omp for
        for (int i = 1; i < n; i++)
            x[i] = (x[i] + y[i - 1]) / 2;
    }
}

// ---------- c) ----------
static int twice = 1;
static void c_seq(void) {
    x[0] = x[0] + 5 * y[0];
    for (int i = 1; i < n; i++) {
        x[i] = x[i] + 5 * y[i];
        if (twice) {
            x[i - 1] = 2 * x[i - 1];
        }
    }
}
static void c_par(void) {
    if (twice) {
#pragma omp parallel for
        for (int i = 0; i < n - 1; i++)
            x[i] = 2 * (x[i] + 5 * y[i]);
        x[n - 1] = x[n - 1] + 5 * y[n - 1];
    } else {
#pragma omp parallel for
        for (int i = 0; i < n; i++)
            x[i] = x[i] + 5 * y[i];
    }
}

static void bench(const char *name, void (*seq)(void), void (*par)(void)) {
    double ts = 1e30, tp = 1e30;
    for (int r = 0; r < reps; r++) {
        init();
        double t = omp_get_wtime();
        seq();
        t = omp_get_wtime() - t;
        if (t < ts) ts = t;
    }
    memcpy(xr, x, n * sizeof *x);
    memcpy(yr, y, n * sizeof *y);
    for (int r = 0; r < reps; r++) {
        init();
        double t = omp_get_wtime();
        par();
        t = omp_get_wtime() - t;
        if (t < tp) tp = t;
    }
    int ok = memcmp(xr, x, n * sizeof *x) == 0 && memcmp(yr, y, n * sizeof *y) == 0;
    printf("%s  threads=%d  n=%d  seq=%.6fs  par=%.6fs  speedup=%.2f  %s\n", name,
           omp_get_max_threads(), n, ts, tp, ts / tp, ok ? "OK" : "MISMATCH");
}

int main(int argc, char **argv) {
    n = argc > 1 ? atoi(argv[1]) : 20000000;
    reps = argc > 2 ? atoi(argv[2]) : 5;
    x = malloc(n * sizeof *x);
    y = malloc(n * sizeof *y);
    z = malloc(n * sizeof *z);
    xr = malloc(n * sizeof *xr);
    yr = malloc(n * sizeof *yr);
    if (!x || !y || !z || !xr || !yr) return 1;

    bench("a)", a_seq, a_par);
    bench("b)", b_seq, b_par);
    twice = 1;
    bench("c) twice=1", c_seq, c_par);
    twice = 0;
    bench("c) twice=0", c_seq, c_par);

    free(x); free(y); free(z); free(xr); free(yr);
    return 0;
}
