# Assignment 07

## Exercise 1

### Snippet 1

```c
L1 for (int i=0; i < n-1; i++) {
S1     x[i] = (y[i] + x[i+1]) / 7;
   }
```

#### Data dependences

Simple dependence test (source at iteration α, sink at iteration β, α ≤ β):

- **Anti-dependence:** the source reads `x[α+1]` and the sink writes `x[β]`. α + 1 = β is solvable with α < β, so `S1 δ⁻¹ S1` with distance (1).
- **True dependence:** the source writes `x[α]` and the sink reads `x[β+1]`. α = β + 1 means β < α, which breaks α ≤ β, so there is **no** true dependence.

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S1: x[i+1] | δ⁻¹ | S1: x[i] | (1) | (<) | X |  | i-loop |

The dependence `S1 δ⁻¹₁ S1` is carried by L1, so L1 cannot be executed in parallel as written.

#### Parallelization / optimization

Anti-dependences can always be eliminated by **variable renaming**. Copy `x` into `x2` first; the anti-dependence then only exists *across* the two loops, which does not prevent parallelizing either loop. The implicit barrier after the first loop preserves it.

```c
#pragma omp parallel for
for (int i = 0; i < n; i++)
    x2[i] = x[i];

#pragma omp parallel for
for (int i = 0; i < n-1; i++)
    x[i] = (y[i] + x2[i+1]) / 7;
```

Optimization without a full copy:

- Because the dependence direction is (<), a sequential forward sweep inside a contiguous block is already correct.
- Only the first element of the next block is at risk. Each thread saves `x[hi]` before a barrier, then processes its block. This needs O(#threads) extra memory instead of O(n).

```c
#pragma omp parallel
{
    int t = omp_get_thread_num(), T = omp_get_num_threads();
    int m = n - 1;
    int lo = (long)m * t / T, hi = (long)m * (t + 1) / T;   // block [lo, hi)
    double boundary = x[hi];        // hi <= n-1, so always valid; saved before any write
    #pragma omp barrier
    for (int i = lo; i < hi - 1; i++)
        x[i] = (y[i] + x[i+1]) / 7;
    if (hi > lo)
        x[hi-1] = (y[hi-1] + boundary) / 7;
}
```

### Snippet 2

```c
L1 for (int i=0; i < n; i++) {
S1     a = (x[i] + y[i]) / (i+1);
S2     z[i] = a;
   }
S3 f = sqrt(a + k);
```

#### Data dependences

`a` is a scalar, so every iteration accesses the same memory location. As the lecture puts it, all scalar assignments cause loop-carried dependences.

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S1: a | δ | S2: a | (0) | (=) |  | X | – |
| D2 | S1: a | δ⁰ | S1: a | (1) | (<) | X |  | i-loop |
| D3 | S2: a | δ⁻¹ | S1: a | (1) | (<) | X |  | i-loop |
| D4 | S1: a (i = n-1) | δ | S3: a | – | – |  |  | – (S3 is outside the loop) |

- D2 and D3 only have distance 1 because dependences are value-based. For larger distances an intervening write to `a` kills the dependence.
- D4 has no distance vector because S1 and S3 are not in a common loop nest. Only the instance S1[n-1] reaches S3.
- `x`, `y` and `z` are only accessed with subscript `i`, so they cause no dependences.

D2 and D3 are carried by L1, so L1 cannot be executed in parallel as written.

#### Parallelization / optimization

```c
#pragma omp parallel for lastprivate(a)
for (int i = 0; i < n; i++) {
    a = (x[i] + y[i]) / (i+1);
    z[i] = a;
}
f = sqrt(a + k);
```

Optimization: `a` is not needed at all, because `z[i]` already holds every value.

```c
#pragma omp parallel for
for (int i = 0; i < n; i++)
    z[i] = (x[i] + y[i]) / (i+1);

f = sqrt(z[n-1] + k);   // assumes n > 0
```

### Snippet 3

```c
L1 for (int i=0; i < n; i++) {
S1     x[i] = y[i] * 2 + b * i;
   }

L2 for (int i=0; i < n; i++) {
S2     y[i] = x[i] + a / (i+1);
   }
```

#### Data dependences

- **Within L1:** S1 writes only `x[i]` and reads only `y[i]`, so L1 carries no dependence.
- **Within L2:** the same holds for S2, so L2 carries no dependence.
- **Between the loops:** S1 and S2 are not in a common loop nest, so there are no distance or direction vectors. Every instance of S1 executes before every instance of S2.

| Dep | Source | Type | Sink | Element pairs | Note |
| --- | --- | --- | --- | --- | --- |
| D1 | S1: x[i] | δ | S2: x[i] | S1[i] → S2[i] (same element) | across loops |
| D2 | S1: y[i] | δ⁻¹ | S2: y[i] | S1[i] → S2[i] (same element) | across loops |

`a` and `b` are only read (input dependence, ignored).

Since neither loop carries a dependence, both L1 and L2 can be executed in parallel as they are. The barrier between them preserves D1 and D2.

#### Parallelization / optimization

D1 and D2 always connect the same index `i`, so **loop fusion** (the inverse of loop distribution) is valid. In the fused loop:

- D1 becomes `S1 δ S2` with distance (0) and direction (=), loop-independent.
- D2 becomes `S1 δ⁻¹ S2` with distance (0) and direction (=), loop-independent.

All dependences are preserved (S1 still executes before S2 for each element, guaranteed by the textual order). No loop-carried dependence is introduced, so the fused loop is fully parallel.

```c
#pragma omp parallel for
for (int i = 0; i < n; i++) {
    x[i] = y[i] * 2 + b * i;        // S1
    y[i] = x[i] + a / (i+1);        // S2
}
```

Benefits of fusion:

- One parallel region instead of two, so one fork/join and barrier less.
- Better data locality: `x[i]` and `y[i]` are reused from cache or registers instead of streaming both arrays through memory twice.

Alternative without fusion: `#pragma omp for schedule(static) nowait` on L1. With the same iteration count and the same static schedule, each thread handles the same `i` values in both loops, so D1 and D2 stay within one thread and the barrier can be dropped.

Note: if `a` is an `int`, `a / (i+1)` is integer division and must not be changed.

## Exercise 2

Implementation and benchmark of all original and parallelized versions: [`ex2.c`](ex2.c). The program checks that the parallel results are bit-identical to the sequential ones.

```sh
gcc -O2 -fopenmp -o ex2 ex2.c -lm
for t in 1 2 4 8 12; do OMP_NUM_THREADS=$t ./ex2 20000000 5; done
```

### a)

```c
   double factor = 1;
L1 for (int i=0; i < n; i++) {
S1     x[i] = factor * y[i];
S2     factor = factor / 2;
   }
```

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S2: factor | δ | S1: factor | (1) | (<) | X |  | i-loop |
| D2 | S2: factor | δ | S2: factor | (1) | (<) | X |  | i-loop |
| D3 | S2: factor | δ⁰ | S2: factor | (1) | (<) | X |  | i-loop |
| D4 | S1: factor | δ⁻¹ | S2: factor | (0) | (=) |  | X | – |

```c
#pragma omp parallel
{
    int t = omp_get_thread_num(), T = omp_get_num_threads();
    int lo = (long)n * t / T, hi = (long)n * (t + 1) / T;
    double factor = ldexp(1.0, -lo);     // closed form: factor(i) = 2^-i
    for (int i = lo; i < hi; i++) {
        x[i] = factor * y[i];
        factor = factor / 2;
    }
}
```

`factor` is an induction variable with the closed form `2^-i`. Each thread computes it once for the start of its block (induction variable substitution), then keeps halving inside the block. This is cheaper than calling `ldexp`/`pow` per element and gives exactly the same results, including the underflow to 0.

### b)

```c
L1 for (int i = 1; i<n; i++) {
S1     x[i] = (x[i] + y[i-1]) / 2;
S2     y[i] = y[i] + z[i] * 3;
   }
```

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S2: y[i] | δ | S1: y[i-1] | (1) | (<) | X |  | i-loop |

```c
#pragma omp parallel
{
    #pragma omp for
    for (int i = 1; i < n; i++)
        y[i] = y[i] + z[i] * 3;          // S2
    // implicit barrier preserves S2 δ S1
    #pragma omp for
    for (int i = 1; i < n; i++)
        x[i] = (x[i] + y[i-1]) / 2;      // S1
}
```

There is no dependence cycle, so the statements can be reordered (S2 before S1) and the loop distributed. D1 then only exists across the two loops, so both loops are fully parallel. One parallel region avoids a second fork/join. `y[0]` is never written, so the read at `i = 1` stays correct.

### c)

```c
S0 x[0] = x[0] + 5 * y[0];
L1 for (int i = 1; i<n; i++) {
S1     x[i] = x[i] + 5 * y[i];
S2     if ( twice ) {
S3         x[i-1] = 2 * x[i-1];
       }
   }
```

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S1: x[i] | δ | S3: x[i-1] | (1) | (<) | X |  | i-loop |
| D2 | S1: x[i] | δ⁰ | S3: x[i-1] | (1) | (<) | X |  | i-loop |
| D3 | S0: x[0] | δ | S3: x[i-1] (i = 1) | – | – |  |  | – (S0 outside loop) |

S3 is also control dependent on S2.

```c
if (twice) {
    #pragma omp parallel for
    for (int i = 0; i < n-1; i++)
        x[i] = 2 * (x[i] + 5 * y[i]);
    x[n-1] = x[n-1] + 5 * y[n-1];
} else {
    #pragma omp parallel for
    for (int i = 0; i < n; i++)
        x[i] = x[i] + 5 * y[i];
}
```

`twice` is loop-invariant, so loop unswitching removes the branch. Element `x[i]` is updated by S1 in iteration `i` and doubled by S3 in iteration `i+1`. Both updates are merged into one iteration, which turns D1 and D2 into loop-independent dependences. S0 is folded into the loop as `i = 0`, and the last element, which is never doubled, is peeled off.

### Measurements

Measured with `./ex2 20000000 5` (best of 5 runs):

| Threads | a) seq | a) par | b) seq | b) par | c) seq | c) par |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | | | | | | |
| 2 | | | | | | |
| 4 | | | | | | |
| 8 | | | | | | |
| 12 | | | | | | |

## Exercise 3

```c
L1 for (int i = 0; i < 4; ++i) {
L2     for (int j = 1; j < 4; ++j) {
S1         a[i + 2][j - 1] = b * a[i][j] + 4;
       }
   }
```

Only iterations with `i ≤ 1` and `j ≥ 2` are involved in a dependence:

| Source (i, j) | Sink (i, j) | Element | Dist Vec | Dir Vec |
| --- | --- | --- | --- | --- |
| (0, 2) | (2, 1) | a[2][1] | (2, -1) | (<, >) |
| (0, 3) | (2, 2) | a[2][2] | (2, -1) | (<, >) |
| (1, 2) | (3, 1) | a[3][1] | (2, -1) | (<, >) |
| (1, 3) | (3, 2) | a[3][2] | (2, -1) | (<, >) |

| Dep | Source | Type | Sink | Dist Vec | Dir Vec | Loop carried | Loop ind. | Carried by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| D1 | S1: a[i+2][j-1] | δ | S1: a[i][j] | (2, -1) | (<, >) | X |  | i-loop (level 1) |

This is a loop-carried **true dependence** `S1 δ₁ S1`. There is no anti-dependence: it would need a write in iteration `i-2` before the read in iteration `i`, which is a true dependence again. L2 carries no dependence. Because the distance in `i` is 2, iterations `i` and `i+1` are also independent.

```c
for (int ii = 0; ii < 4; ii += 2) {
    #pragma omp parallel for collapse(2)
    for (int i = ii; i < ii + 2; ++i)
        for (int j = 1; j < 4; ++j)
            a[i + 2][j - 1] = b * a[i][j] + 4;
}
```

The i-loop is split into blocks of 2 that run one after another, and each block (2 × 3 = 6 iterations) runs fully in parallel. Simply parallelizing the inner j-loop would also be valid. With only 12 iterations in total, though, the sequential loop is faster in practice, since the parallelization overhead is larger than the work.
