#pragma once

#include "raylib.h"
#include "config.h"

typedef struct {
    float *x, *y;
    float *vx, *vy; // velocity measured in px/s
    float *initial_mass;
    float *mass;
    float *radius;
    Color *color;
    int active_count;
    int capacity;
} ParticlePool;

void init_particle_pool(ParticlePool* particle_pool, int capacity, int seed);
void cleanup_particle_pool(ParticlePool* particle_pool);
float calculate_particle_radius(float particle_mass, Config* config);
Color calculate_particle_color(float particle_mass, float initial_mass);
void copy_particle(ParticlePool* particle_pool, int source_idx, int dest_idx);
