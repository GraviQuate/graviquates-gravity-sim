CC = gcc
RAYLIB_PATH = C:/raylib/raylib/src
INCLUDES = -I$(RAYLIB_PATH)
LDFLAGS = -L$(RAYLIB_PATH)
LDLIBS = -lraylib -lopengl32 -lgdi32 -lwinmm

BASE_CFLAGS = -Wall -Wextra $(INCLUDES)

all: sim_scalar.exe sim_avx2.exe

# Scalar build (baseline)
sim_scalar.exe: main.c
	$(CC) $(BASE_CFLAGS) -O2 -fno-tree-vectorize main.c $(LDFLAGS) $(LDLIBS) -o sim_scalar.exe

# AVX2 build
sim_avx2.exe: main.c
	$(CC) $(BASE_CFLAGS) -O3 -mavx2 -mfma -DUSE_AVX2 main.c $(LDFLAGS) $(LDLIBS) -o sim_avx2.exe

clean:
	rm -f sim_scalar.exe sim_avx2.exe
