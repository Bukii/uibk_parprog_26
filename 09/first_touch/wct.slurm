#!/bin/bash
#SBATCH --partition=lva
#SBATCH --job-name first_touch
#SBATCH --output=output.log
#SBATCH --ntasks=1
#SBATCH --exclusive

export OMP_NUM_THREADS=12 OMP_PLACES=cores OMP_PROC_BIND=close
for mode in 0 1; do ./first_touch_omp 40000 $mode; done
