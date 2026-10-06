#pragma once

typedef struct framelog FrameLog;
typedef struct simlog SimulationLog;

SimulationLog* init_logger(int max_frames);
void cleanup_logger(SimulationLog* sim_log);
void write_frame_log(SimulationLog* sim_log, int active_count, float physics_ms, float collision_ms, float draw_ms, float frame_end_ms);
void dump_sim_log_to_csv(SimulationLog* sim_log);
