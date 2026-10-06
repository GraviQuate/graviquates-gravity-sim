#pragma once

typedef struct config {
    int window_width;
    int window_height;
    int seed;
    int particle_capacity;
    float init_rand_max_velocity_per_axis;
    float init_rand_max_mass;
    float gravitational_constant;
    float epsilon;
    float base_radius;
    int sim_log_frame_capacity;
} Config;

void load_config_defaults(Config* config);
int load_config_from_file(Config* config, char* filename);
