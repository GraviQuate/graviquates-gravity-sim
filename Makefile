SHELL = sh

CC = gcc
RAYLIB_PATH = C:/raylib/raylib/src
INCLUDES = -I$(RAYLIB_PATH)
LDFLAGS = -L$(RAYLIB_PATH)
LDLIBS = -lraylib -lopengl32 -lgdi32 -lwinmm

# -MMD -MP generates .d files so changes to log.h trigger a rebuild
BASE_CFLAGS = -Wall -Wextra $(INCLUDES) -MMD -MP
SCALAR_CFLAGS = -O2 -fno-tree-vectorize
AVX2_CFLAGS = -O3 -mavx2 -mfma -DUSE_AVX2

SRCS = src/main.c src/log.c src/config.c src/particle_pool.c src/scenarios.c
SCALAR_OBJS = $(SRCS:src/%.c=build/scalar/%.o)
AVX2_OBJS = $(SRCS:src/%.c=build/avx2/%.o)

all: sim_scalar.exe sim_avx2.exe

# Scalar build (baseline)
sim_scalar.exe: $(SCALAR_OBJS)
	$(CC) $^ $(LDFLAGS) $(LDLIBS) -o $@

build/scalar/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(BASE_CFLAGS) $(SCALAR_CFLAGS) -c $< -o $@

# AVX2 build
sim_avx2.exe: $(AVX2_OBJS)
	$(CC) $^ $(LDFLAGS) $(LDLIBS) -o $@

build/avx2/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(BASE_CFLAGS) $(AVX2_CFLAGS) -c $< -o $@

clean:
	rm -rf build sim_scalar.exe sim_avx2.exe

.PHONY: all clean

-include $(SCALAR_OBJS:.o=.d) $(AVX2_OBJS:.o=.d)
