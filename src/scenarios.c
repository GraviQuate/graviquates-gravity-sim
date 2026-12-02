#include "scenarios.h"

#include <stdlib.h>

#include "particle_pool.h"

void scenario_random_cloud(ParticlePool* particle_pool, Config* config) {
    particle_pool->active_count = particle_pool->capacity;
    for (int i = 0; i < particle_pool->capacity; i++) {
        particle_pool->x[i] = ((float)rand()/(float)(RAND_MAX)) * config->window_width;
        particle_pool->y[i] = ((float)rand()/(float)(RAND_MAX)) * config->window_height;
        particle_pool->vx[i] = ((float)rand()/(float)RAND_MAX * 2.0 - 1.0) * config->init_rand_max_velocity_per_axis;
        particle_pool->vy[i] = ((float)rand()/(float)RAND_MAX * 2.0 - 1.0) * config->init_rand_max_velocity_per_axis;
        particle_pool->initial_mass[i] = 0.5 + ((float)rand()/(float)RAND_MAX) * config->init_rand_max_mass;
        particle_pool->mass[i] = particle_pool->initial_mass[i];
        particle_pool->radius[i] = calculate_particle_radius(particle_pool->mass[i], config->base_radius);
        particle_pool->color[i] = calculate_particle_color(particle_pool->mass[i], particle_pool->mass[i]);
    }
}
