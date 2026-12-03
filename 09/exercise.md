# Assignment 09

## Exercise 1

### Parallelization

- Initialization loop: `#pragma omp parallel for schedule(static)` over the rows `i`
- Compute loop: `#pragma omp parallel for schedule(static) reduction(+:sum)`
- Allocation (`malloc` per row) stays sequential. It only reserves virtual address space; no physical page is assigned yet

### Thread-to-core mapping

Thread placement is controlled by the OpenMP environment variables (no code change needed):

```bash
export OMP_NUM_THREADS=12
export OMP_PLACES=cores       # one place = one physical core (both hyperthreads of it)
export OMP_PROC_BIND=close    # or "true"/"spread": threads are pinned, never migrated
```

With `OMP_PLACES=cores` each thread is bound to one physical core, so it cannot migrate and no two threads share a core. Alternatives: `OMP_PLACES=threads` (hardware threads), explicit lists `OMP_PLACES="{0},{1},..."`. Verify with `OMP_DISPLAY_AFFINITY=true`.

Without binding the OS may migrate threads to a core on another NUMA node, away from the memory they touched first, which makes first-touch placement useless.

### Demonstrating the first-touch effect

A page is placed on the NUMA node of the thread that **first writes** it (not at `malloc`). So the only thing to change is *who* runs the init loop: all threads (first touch used) or only the main thread (first touch not used). `first_touch_omp` selects this with a second argument:

Result on LCC3 (2 sockets): with sequential init the compute loop is ~1.9x slower (0.648 s vs 0.341 s), because threads on the other socket read remote memory and one memory controller serves everyone. The loop is memory-bound, so it reacts strongly to this. Init is ~6.6x slower (5.475 s vs 0.828 s) since a single thread writes all 12.8 GB.

| case (12 threads, n=40000) | init [s] | compute [s] | total [s] |
|----------------------------|----------|-------------|-----------|
| parallel init (first touch) | 0.828 | 0.341 | 2.277 |
| sequential init (no first touch) | 5.475 | 0.648 | 7.023 |

### Do loop scheduling strategies affect first touch?

Yes. First touch only helps if **the thread that touches a page first is the thread that later uses it**.

- `schedule(static)` (same in init and compute loop) assigns the same contiguous iteration chunks to the same threads each time. A thread therefore touches the rows it later computes on and all accesses are local. This is why the init and compute loops above both use `static`.
- `schedule(static, chunk)` also gives a deterministic mapping, which is fine as long as both loops use the same chunk size.
- `schedule(dynamic)` / `guided` (and `runtime` set to those): the iteration-to-thread mapping is decided at runtime and differs between loops and runs. A page touched by thread A in the init loop is likely processed by thread B in the compute loop, so a large part of the accesses become remote again, and the benefit is lost or random. Dynamic scheduling can also hurt locality in the init loop itself, but it may still be preferable for load-balancing irregular work. This is the trade-off between locality and load balance.
