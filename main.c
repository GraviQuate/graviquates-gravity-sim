#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "raylib.h"

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;
const int SEED = -1; // Random seed by default
const int INITIAL_AMT_PARTICLES = 5000;
const float INITIAL_MAX_VELOCITY = 1.0; // Max velocity along a single axis on initialization
const float INITIAL_MAX_MASS = 20.0; // Max mass on initialization
const float GRAVITATIONAL_CONSTANT = 5.0;
const float EPSILON = 5.0; // Softening parameter to avoid inf velocities
const float BASE_RADIUS = 0.5;

#ifdef USE_AVX2
const char* BUILD_TYPE = "avx2";
#else
const char* BUILD_TYPE = "scalar";
#endif

typedef struct {
    float *x, *y;
    float *vx, *vy; // velocity measured in px/s
    float *initial_mass;
    float *mass;
    float *radius;
    Color *color;
    int active_count;
} ParticlePool;

#define MAX_RECORDED_FRAMES 100000;

typedef struct {
    int particle_count;
    float physics_ms;
    float collision_ms;
    float draw_ms;
    float total_ms;
} FrameLog;

typedef struct {
    FrameLog* frame_logs;
    int count;
    int capacity;
} SimulationLog;

void init_logger(SimulationLog* sim_log) {
    sim_log->count = 0;
    sim_log->capacity = MAX_RECORDED_FRAMES;
    sim_log->frame_logs = (FrameLog*) malloc(sim_log->capacity * sizeof(FrameLog));
}

void cleanup_logger(SimulationLog* sim_log) {
    free(sim_log->frame_logs);
}

void dump_sim_log_to_csv(SimulationLog* sim_log) {
    char filename[20];
    sprintf(filename, "sim_log_%s.csv", BUILD_TYPE);
    FILE* f = fopen(filename, "w");

    if (!f) {
        printf("Failed to open file %s for logging", filename);
        return;
    }

    fprintf(f, "active_particles,physics_ms,collision_ms,draw_ms,total_frame_ms\n");
    for (int i = 0; i < sim_log->count; i++) {
        fprintf(f, "%d,%f,%f,%f,%f\n",
            sim_log->frame_logs[i].particle_count,
            sim_log->frame_logs[i].physics_ms,
            sim_log->frame_logs[i].collision_ms,
            sim_log->frame_logs[i].draw_ms,
            sim_log->frame_logs[i].total_ms
        );
    }

    fclose(f);
    printf("Wrote %d frame logs to %s\n", sim_log->count, filename);
}

float calculate_particle_radius(float particle_mass) {
    return BASE_RADIUS * sqrt(particle_mass);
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

void init_particle_pool(ParticlePool* particle_pool, int seed) {
    if (seed == -1) {
        srand(time(NULL));
    }
    else {
        srand(seed);
    }

    // Allocate memory
    particle_pool->x = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->y = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->vx = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->vy = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->mass = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->radius = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->initial_mass = (float *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(float), 32);
    particle_pool->active_count = INITIAL_AMT_PARTICLES;
    particle_pool->color = (Color *)_aligned_malloc(INITIAL_AMT_PARTICLES * sizeof(Color), 32);

    // Set random values for particle properties
    for (int i = 0; i < INITIAL_AMT_PARTICLES; i++) {
        particle_pool->x[i] = ((float)rand()/(float)(RAND_MAX)) * WINDOW_WIDTH;
        particle_pool->y[i] = ((float)rand()/(float)(RAND_MAX)) * WINDOW_HEIGHT;
        particle_pool->vx[i] = ((float)rand()/(float)RAND_MAX * 2.0 - 1.0) * INITIAL_MAX_VELOCITY;
        particle_pool->vy[i] = ((float)rand()/(float)RAND_MAX * 2.0 - 1.0) * INITIAL_MAX_VELOCITY;
        particle_pool->initial_mass[i] = 0.5 + ((float)rand()/(float)RAND_MAX) * INITIAL_MAX_MASS;
        particle_pool->mass[i] = particle_pool->initial_mass[i];
        particle_pool->radius[i] = calculate_particle_radius(particle_pool->mass[i]);
        particle_pool->color[i] = calculate_particle_color(particle_pool->mass[i], particle_pool->mass[i]);
    }
}

void cleanup_particle_pool(ParticlePool* particle_pool) {
    _aligned_free(particle_pool->x);
    _aligned_free(particle_pool->y);
    _aligned_free(particle_pool->vx);
    _aligned_free(particle_pool->vy);
    _aligned_free(particle_pool->mass);
    _aligned_free(particle_pool->radius);
    _aligned_free(particle_pool->initial_mass);
}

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

void update_particle_properties_avx2(ParticlePool* particle_pool) {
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
        __m256 gravitational_constant = _mm256_set1_ps(GRAVITATIONAL_CONSTANT);
        __m256 epsilon_sqrd = _mm256_set1_ps(EPSILON*EPSILON);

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
            float dist_sqrd = dist_x*dist_x + dist_y*dist_y + EPSILON*EPSILON;
            float dist = sqrtf(dist_sqrd);

            f_ax_sum += (GRAVITATIONAL_CONSTANT * particle_pool->mass[j] * dist_x) / (dist_sqrd*dist);
            f_ay_sum += (GRAVITATIONAL_CONSTANT * particle_pool->mass[j] * dist_y) / (dist_sqrd*dist);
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

void update_particle_properties_scalar(ParticlePool* particle_pool) {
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
            float dist_sqrd = dist_x*dist_x + dist_y*dist_y + EPSILON*EPSILON;
            float dist = sqrtf(dist_sqrd);

            ax += (GRAVITATIONAL_CONSTANT * particle_pool->mass[j] * dist_x) / (dist_sqrd*dist);
            ay += (GRAVITATIONAL_CONSTANT * particle_pool->mass[j] * dist_y) / (dist_sqrd*dist);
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


void update_particle_properties(ParticlePool* particle_pool) {
    #ifdef USE_AVX2
        update_particle_properties_avx2(particle_pool);
    #else
        update_particle_properties_scalar(particle_pool);
    #endif
}

void copy_particle(ParticlePool* particle_pool, int source_idx, int dest_idx) {
    particle_pool->x[dest_idx] = particle_pool->x[source_idx];
    particle_pool->y[dest_idx] = particle_pool->y[source_idx];
    particle_pool->vx[dest_idx] = particle_pool->vx[source_idx];
    particle_pool->vy[dest_idx] = particle_pool->vy[source_idx];
    particle_pool->mass[dest_idx] = particle_pool->mass[source_idx];
    particle_pool->initial_mass[dest_idx] = particle_pool->initial_mass[source_idx];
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

void merge_colliding_masses(ParticlePool* particle_pool) {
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
                particle_pool->radius[i] = calculate_particle_radius(new_mass);
                particle_pool->color[i] = calculate_particle_color(new_mass, particle_pool->initial_mass[i]);

                copy_particle(particle_pool, particle_pool->active_count - 1, j);
                particle_pool->active_count--;
                j--;
            }
        }
    }
}

int main() {
    ParticlePool particle_pool;
    SimulationLog sim_log;

    // Raylib init
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "GraviQuate's Gravity Simulation");
    // SetTargetFPS(165);

    // Simulation init
    init_particle_pool(&particle_pool, SEED);
    init_logger(&sim_log);

    while (!WindowShouldClose()) {
        double frame_start_ms = GetTime();

        double t0 = GetTime();
        update_particle_properties(&particle_pool);
        double physics_ms = (GetTime() - t0) * 1000.0;

        double t1 = GetTime();
        merge_colliding_masses(&particle_pool);
        double collision_ms = (GetTime() - t1) * 1000.0;

        BeginDrawing();
        ClearBackground(BLACK);

        double t2 = GetTime();
        for (int i = 0; i < particle_pool.active_count; i++) {
            float r = particle_pool.radius[i];
            Color c = particle_pool.color[i];
            // DrawCircleV((Vector2){particle_pool.x[i], particle_pool.y[i]}, r, c);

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
        DrawText(TextFormat("%d Particles", particle_pool.active_count), WINDOW_WIDTH-220, 20, 20, GREEN);
        DrawText(TextFormat("Physics: %.3f ms", physics_ms), 20, 100, 20, GREEN);
        DrawText(TextFormat("Collision Pass: %.3f ms", collision_ms), 20, 125, 20, RED);
        DrawText(TextFormat("Draw Time: %.3f ms", draw_ms), 20, 150, 20, BLUE);

        double frame_end_ms = (GetTime() - frame_start_ms) * 1000.0;

        if (sim_log.count < sim_log.capacity) {
            sim_log.frame_logs[sim_log.count++] = (FrameLog){
                .particle_count = particle_pool.active_count,
                .physics_ms = physics_ms,
                .collision_ms = collision_ms,
                .draw_ms = draw_ms,
                .total_ms = frame_end_ms
            };
        }

        EndDrawing();
    }

    // Raylib cleanup
    CloseWindow();

    // Simulation cleanup
    cleanup_particle_pool(&particle_pool);
    dump_sim_log_to_csv(&sim_log);
    cleanup_logger(&sim_log);
    return 0;
}
