#include "particle_pool.h"

#include <stdlib.h>
#include <time.h>
#include <math.h>
#include "raylib.h"
#include "config.h"

void init_particle_pool(ParticlePool* particle_pool, int capacity, int seed) {
    if (seed == -1) {
        srand(time(NULL));
    }
    else {
        srand(seed);
    }

    // Allocate memory
    particle_pool->x = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->y = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->vx = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->vy = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->mass = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->radius = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->initial_mass = (float *)_aligned_malloc(capacity * sizeof(float), 32);
    particle_pool->color = (Color *)_aligned_malloc(capacity * sizeof(Color), 32);

    particle_pool->capacity = capacity;
}

void cleanup_particle_pool(ParticlePool* particle_pool) {
    _aligned_free(particle_pool->x);
    _aligned_free(particle_pool->y);
    _aligned_free(particle_pool->vx);
    _aligned_free(particle_pool->vy);
    _aligned_free(particle_pool->mass);
    _aligned_free(particle_pool->radius);
    _aligned_free(particle_pool->initial_mass);
    _aligned_free(particle_pool->color);
}

float calculate_particle_radius(float particle_mass, Config* config) {
    return config->base_radius * sqrt(particle_mass);
}

// Calculates the color of a particle based on it's mass and
// the amount of colors available in the pallete
Color calculate_particle_color(float particle_mass, float initial_mass) {
    float t = log2f(particle_mass / initial_mass) / 6.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    // Smooth gradient from Blue (220) down to Red (0)
    return ColorFromHSV((1.0f - t) * 220.0f, 0.85f, 0.95f);
}

void copy_particle(ParticlePool* particle_pool, int source_idx, int dest_idx) {
    particle_pool->x[dest_idx] = particle_pool->x[source_idx];
    particle_pool->y[dest_idx] = particle_pool->y[source_idx];
    particle_pool->vx[dest_idx] = particle_pool->vx[source_idx];
    particle_pool->vy[dest_idx] = particle_pool->vy[source_idx];
    particle_pool->mass[dest_idx] = particle_pool->mass[source_idx];
    particle_pool->initial_mass[dest_idx] = particle_pool->initial_mass[source_idx];
}
