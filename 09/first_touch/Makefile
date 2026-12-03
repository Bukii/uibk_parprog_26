CC = gcc
CFLAGS = -std=gnu11 -Wall -Werror -Wextra -O3 -fopenmp

.PHONY: all
all: first_touch first_touch_omp

.PHONY: clean
clean:
	$(RM) first_touch first_touch_omp

first_touch: first_touch.c

first_touch_omp: first_touch_omp.c
