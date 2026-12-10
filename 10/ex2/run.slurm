#!/bin/bash
#SBATCH --partition=lva
#SBATCH --job-name vecmadd2
#SBATCH --output=output.log
#SBATCH --ntasks=1
#SBATCH --exclusive

# usage: module load gcc/12.2.0; make; sbatch run.slurm
SIZE=2048

for exe in vecmadd_seq vecmadd_omp vecmadd_seq_double vecmadd_omp_double; do
    echo "== $exe"
    ./$exe $SIZE
done

echo "== perf, size $SIZE"
for ev in r0110:X87 r1010:SSE_FP_PACKED r2010:SSE_FP_SCALAR r4010:SSE_SINGLE r8010:SSE_DOUBLE; do
    for exe in vecmadd_seq vecmadd_omp vecmadd_seq_double vecmadd_omp_double; do
        echo "-- $exe ${ev#*:}"
        perf stat -e ${ev%%:*} ./$exe $SIZE 2>&1
    done
done
