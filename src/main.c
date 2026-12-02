#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "raylib.h"

#include "config.h"
#include "scenarios.h"
#include "particle_pool.h"
#include "log.h"

#ifdef USE_AVX2
#include <immintrin.h>

// Fast horizontal sum helper
float hsum256(__m256 v) {
    __m128 lo = _mm256_castps256_ps128(v);
    __m128 hi = _mm256_extractf128_ps(v, 1);
    __m128 sum128 = _mm_add_ps(lo, hi);
    sum128 = _mm_hadd_ps(sum128, sum128);
    sum128 = _mm_hadd_ps(sum128, sum128);
    return _mm_cvtss_f32(sum128);
}

void update_particle_properties_avx2(ParticlePool* particle_pool, Config* config) {
    float f_dt = GetFrameTime();
    __m256 dt = _mm256_set1_ps(f_dt);

    // We calculate the limit for avx2 8 float simd
    int vector_limit = particle_pool->active_count & ~7;

    // Update particle velocities
    for (int i = 0; i < particle_pool->active_count; i++) {
        // Set accumulators
        __m256 ax_sum = _mm256_setzero_ps();
        __m256 ay_sum = _mm256_setzero_ps();

        // Broadcast some vars into 8 lanes
        __m256 xi = _mm256_set1_ps(particle_pool->x[i]);
        __m256 yi = _mm256_set1_ps(particle_pool->y[i]);
        __m256 gravitational_constant = _mm256_set1_ps(config->gravitational_constant);
        __m256 epsilon_sqrd = _mm256_set1_ps(config->epsilon*config->epsilon);

        for (int j = 0; j < vector_limit; j+=8) {
            __m256 xj = _mm256_load_ps((particle_pool->x)+j);
            __m256 yj = _mm256_load_ps((particle_pool->y)+j);
            __m256 mass_j = _mm256_load_ps((particle_pool->mass)+j);

            __m256 delta_x = _mm256_sub_ps(xj, xi);
            __m256 delta_y = _mm256_sub_ps(yj, yi);
            __m256 dist_sqrd = _mm256_fmadd_ps(delta_x, delta_x, epsilon_sqrd);
            dist_sqrd = _mm256_fmadd_ps(delta_y, delta_y, dist_sqrd);
            __m256 dist = _mm256_sqrt_ps(dist_sqrd);
            __m256 dist_cubed = _mm256_mul_ps(dist, dist_sqrd);
            __m256 inv_dist_cubed = _mm256_div_ps(_mm256_set1_ps(1.0), dist_cubed);

            __m256 force_factor = _mm256_mul_ps(gravitational_constant, mass_j);
            force_factor = _mm256_mul_ps(force_factor, inv_dist_cubed);

            ax_sum = _mm256_fmadd_ps(delta_x, force_factor, ax_sum);
            ay_sum = _mm256_fmadd_ps(delta_y, force_factor, ay_sum);
        }

        float f_ax_sum = hsum256(ax_sum);
        float f_ay_sum = hsum256(ay_sum);

        // If active count is not a multiple of 8, there will be remainders
        // We will do a normal scalar loop for these
        for (int j = vector_limit; j < particle_pool->active_count; j++) {
            float dist_x = particle_pool->x[j] - particle_pool->x[i];
            float dist_y = particle_pool->y[j] - particle_pool->y[i];
            float dist_sqrd = dist_x*dist_x + dist_y*dist_y + config->epsilon*config->epsilon;
            float dist = sqrtf(dist_sqrd);

            f_ax_sum += (config->gravitational_constant * particle_pool->mass[j] * dist_x) / (dist_sqrd*dist);
            f_ay_sum += (config->gravitational_constant * particle_pool->mass[j] * dist_y) / (dist_sqrd*dist);
        }

        particle_pool->vx[i] += f_ax_sum * f_dt;
        particle_pool->vy[i] += f_ay_sum * f_dt;
    }

    // Update particle positions
    for (int i = 0; i < vector_limit; i+=8) {
        __m256 x = _mm256_load_ps((particle_pool->x)+i);
        __m256 y = _mm256_load_ps((particle_pool->y)+i);
        __m256 vx = _mm256_load_ps((particle_pool->vx)+i);
        __m256 vy = _mm256_load_ps((particle_pool->vy)+i);

        x = _mm256_fmadd_ps(vx, dt, x);
        y = _mm256_fmadd_ps(vy, dt, y);

        _mm256_store_ps((particle_pool->x)+i, x);
        _mm256_store_ps((particle_pool->y)+i, y);
    }

    for (int i = vector_limit; i < particle_pool->active_count; i++) {
        particle_pool->x[i] += particle_pool->vx[i] * f_dt;
        particle_pool->y[i] += particle_pool->vy[i] * f_dt;
    }
}
#else

void update_particle_properties_scalar(ParticlePool* particle_pool, Config* config) {
    float dt = GetFrameTime();

    for (int i = 0; i < particle_pool->active_count; i++) {
        float ax = 0.0;
        float ay = 0.0;

        for (int j = 0; j < particle_pool->active_count; j++) {
            if (i == j) {
                continue;
            }

            float dist_x = particle_pool->x[j] - particle_pool->x[i];
            float dist_y = particle_pool->y[j] - particle_pool->y[i];
            float dist_sqrd = dist_x*dist_x + dist_y*dist_y + config->epsilon*config->epsilon;
            float dist = sqrtf(dist_sqrd);

            ax += (config->gravitational_constant * particle_pool->mass[j] * dist_x) / (dist_sqrd*dist);
            ay += (config->gravitational_constant * particle_pool->mass[j] * dist_y) / (dist_sqrd*dist);
        }
        particle_pool->vx[i] += ax * dt;
        particle_pool->vy[i] += ay * dt;
    }

    for (int i = 0; i < particle_pool->active_count; i++) {
        particle_pool->x[i] += particle_pool->vx[i] * dt;
        particle_pool->y[i] += particle_pool->vy[i] * dt;
    }
}
#endif


void update_particle_properties(ParticlePool* particle_pool, Config* config) {
    #ifdef USE_AVX2
        update_particle_properties_avx2(particle_pool, config);
    #else
        update_particle_properties_scalar(particle_pool, config);
    #endif
}

// This function is called potentially millions of times
// to avoid function call overhead, we tell gcc to inline it
static inline int detect_collision(ParticlePool* particle_pool, int i, int j) {
    float dist_x = particle_pool->x[j] - particle_pool->x[i];
    float r_sum = particle_pool->radius[i] + particle_pool->radius[j];

    if (fabsf(dist_x) >= r_sum) {
        return 0;
    }

    float dist_y = particle_pool->y[j] - particle_pool->y[i];

    if (fabsf(dist_y) >= r_sum) {
        return 0;
    }

    float dist_sqrd = dist_x*dist_x + dist_y*dist_y;

    if (dist_sqrd < r_sum*r_sum) {
        return 1;
    }
    return 0;
}

void merge_colliding_masses(ParticlePool* particle_pool, float base_radius) {
    for (int i = 0; i < particle_pool->active_count; i++) {
        for (int j = i+1; j < particle_pool->active_count; j++) {
            if (detect_collision(particle_pool, i, j)) {
                // Conserve mass and momentum
                float new_mass = particle_pool->mass[i] + particle_pool->mass[j];
                float new_vx = (particle_pool->mass[i]*particle_pool->vx[i] + particle_pool->mass[j]*particle_pool->vx[j]) / new_mass;
                float new_vy = (particle_pool->mass[i]*particle_pool->vy[i] + particle_pool->mass[j]*particle_pool->vy[j]) / new_mass;

                // New position is at center of mass
                float new_x = (particle_pool->mass[i]*particle_pool->x[i] + particle_pool->mass[j]*particle_pool->x[j]) / (particle_pool->mass[i] + particle_pool->mass[j]);
                float new_y = (particle_pool->mass[i]*particle_pool->y[i] + particle_pool->mass[j]*particle_pool->y[j]) / (particle_pool->mass[i] + particle_pool->mass[j]);

                particle_pool->x[i] = new_x;
                particle_pool->y[i] = new_y;
                particle_pool->vx[i] = new_vx;
                particle_pool->vy[i] = new_vy;
                particle_pool->mass[i] = new_mass;
                particle_pool->radius[i] = calculate_particle_radius(new_mass, base_radius);
                particle_pool->color[i] = calculate_particle_color(new_mass, particle_pool->initial_mass[i]);

                copy_particle(particle_pool, particle_pool->active_count - 1, j);
                particle_pool->active_count--;
                j--;
            }
        }
    }
}

int main(int argc, char* argv[]) {
    Config config;
    ParticlePool particle_pool;
    SimulationLog* sim_log;

    // Simulation init
    load_config_defaults(&config);

    if (argc > 1) {
        load_config_from_file(&config, argv[1]);
    }
    else {
        load_config_from_file(&config, "config.txt");
    }

    init_particle_pool(&particle_pool, config.particle_capacity);
    scenario_random_cloud(&particle_pool, &config);
    sim_log = init_logger(config.sim_log_frame_capacity);

    // Raylib init
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(config.window_width, config.window_height, "GraviQuate's Gravity Simulation");
    // SetTargetFPS(165);

    while (!WindowShouldClose()) {
        double frame_start_ms = GetTime();

        double t0 = GetTime();
        update_particle_properties(&particle_pool, &config);
        double physics_ms = (GetTime() - t0) * 1000.0;

        double t1 = GetTime();
        merge_colliding_masses(&particle_pool, config.base_radius);
        double collision_ms = (GetTime() - t1) * 1000.0;

        BeginDrawing();
        ClearBackground(BLACK);

        double t2 = GetTime();
        for (int i = 0; i < particle_pool.active_count; i++) {
            float r = particle_pool.radius[i];
            Color c = particle_pool.color[i];
            // DrawCircleV((Vector2){particle_pool.x[i], particle_pool.y[i]}, r, c);

            // We draw smaller particles as pixels and rects as circles are expensive
            if (r <= 1.5f) {
                DrawPixelV((Vector2){ particle_pool.x[i], particle_pool.y[i] }, c);
            } else if (r <= 3.0f) {
                DrawRectangle(particle_pool.x[i] - r, particle_pool.y[i] - r, (int)(r * 2), (int)(r * 2), c);
            } else {
                DrawCircleV((Vector2){ particle_pool.x[i], particle_pool.y[i] }, r, c);
            }
        }
        double draw_ms = (GetTime() - t2) * 1000.0;

        // HUD
        DrawFPS(20, 20);
        DrawText(TextFormat("%d Particles", particle_pool.active_count), config.window_width-220, 20, 20, GREEN);
        DrawText(TextFormat("Physics: %.3f ms", physics_ms), 20, 100, 20, GREEN);
        DrawText(TextFormat("Collision Pass: %.3f ms", collision_ms), 20, 125, 20, RED);
        DrawText(TextFormat("Draw Time: %.3f ms", draw_ms), 20, 150, 20, BLUE);

        double frame_end_ms = (GetTime() - frame_start_ms) * 1000.0;

        write_frame_log(sim_log, particle_pool.active_count, physics_ms, collision_ms, draw_ms, frame_end_ms);

        EndDrawing();
    }

    // Raylib cleanup
    CloseWindow();

    // Simulation cleanup
    cleanup_particle_pool(&particle_pool);
    dump_sim_log_to_csv(sim_log);
    cleanup_logger(sim_log);
    return 0;
}
