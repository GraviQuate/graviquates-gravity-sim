#include "log.h"

#include <stdio.h>
#include <stdlib.h>

typedef struct framelog {
    int particle_count;
    float physics_ms;
    float collision_ms;
    float draw_ms;
    float total_ms;
} FrameLog;

typedef struct simlog {
    FrameLog* frame_logs;
    int count;
    int capacity;
} SimulationLog;

#ifdef USE_AVX2
const char* BUILD_TYPE = "avx2";
#else
const char* BUILD_TYPE = "scalar";
#endif

SimulationLog* init_logger(int max_frames) {
    SimulationLog* sim_log = (SimulationLog*) malloc(sizeof(SimulationLog));

    sim_log->count = 0;
    sim_log->capacity = max_frames;
    sim_log->frame_logs = (FrameLog*) malloc(sim_log->capacity * sizeof(FrameLog));

    return sim_log;
}

void cleanup_logger(SimulationLog* sim_log) {
    free(sim_log->frame_logs);
    free(sim_log);
}

void write_frame_log(SimulationLog* sim_log, int active_count, float physics_ms, float collision_ms, float draw_ms, float frame_end_ms) {
    if (sim_log->count < sim_log->capacity) {
        sim_log->frame_logs[sim_log->count++] = (FrameLog){
            .particle_count = active_count,
            .physics_ms = physics_ms,
            .collision_ms = collision_ms,
            .draw_ms = draw_ms,
            .total_ms = frame_end_ms
        };
    }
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
