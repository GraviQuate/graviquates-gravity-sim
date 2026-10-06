#include "config.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static char* strip_whitespace(char* s) {
    char* result;

    // Strip leading whitespace
    while(isspace((unsigned char) *s)) {
        s++;
    }
    result = s;

    if (*s == '\0') return result;

    // Walk to end of string, then step back one char
    while(*s) s++;
    s--;

    // Strip trailing whitespace
    while(s > result && isspace((unsigned char) *s)) {
        *s = '\0';
        s--;
    }

    return result;
}

static int is_value_malformed(char* s, char* endptr) {
    if (endptr == s) {
        return 1;
    }
    else if (*endptr != '\0') {
        return 1;
    }

    return 0;
}

// Helpers return 0 on success, 1 on malformed values
static int parse_int_value(char* s, int* buf) {
    char* endptr;
    int n = strtol(s, &endptr, 10);

    if (is_value_malformed(s, endptr)) {
        return 1;
    }

    *buf = n;
    return 0;
}

static int parse_float_value(char* s, float* buf) {
    char* endptr;
    float n = strtof(s, &endptr);

    if (is_value_malformed(s, endptr)) {
        return 1;
    }

    *buf = n;
    return 0;
}


void load_config_defaults(Config* config) {
    config->window_width = 1280;
    config->window_height = 720;
    config->seed = -1;
    config->particle_capacity = 1000;
    config->init_rand_max_velocity_per_axis = 0.0;
    config->init_rand_max_mass = 20.0;
    config->gravitational_constant = 5.0;
    config->epsilon = 1.0;
    config->base_radius = 0.5;
    config->sim_log_frame_capacity = 100000;
}

int load_config_from_file(Config* config, char* filename) {
    FILE* f = fopen(filename, "r");
    char curr_line[256];
    int curr_line_num = 0;

    char* stripped_line;
    char* key;
    char* value;

    if (f == NULL) {
        perror(filename);
        return 1;
    }

    while(fgets(curr_line, 256, f) != NULL) {
        curr_line_num++;

        // Strip newline and whitespaces
        curr_line[strcspn(curr_line, "\r\n")] = 0;
        stripped_line = strip_whitespace(curr_line);

        if (stripped_line[0] == '#' || stripped_line[0] == '\0') {
            continue;
        }

        char* delimiter = strchr(stripped_line, '=');
        if (delimiter == NULL) {
            fprintf(stderr, "No '=' found at %s:%d\n", filename, curr_line_num);
            continue;
        }
        *delimiter = '\0';

        key = strip_whitespace(stripped_line);
        value = strip_whitespace(delimiter+1);

        if (*key == '\0') {
            fprintf(stderr, "Key empty at %s:%d\n", filename, curr_line_num);
            continue;
        }
        if (*value == '\0') {
            fprintf(stderr, "Value empty at %s:%d\n", filename, curr_line_num);
            continue;
        }

        if (!strcmp(key, "window_width")) {
            if (parse_int_value(value, &config->window_width)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "window_height")) {
            if (parse_int_value(value, &config->window_height)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "seed")) {
            if (parse_int_value(value, &config->seed)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "particle_capacity")) {
            if (parse_int_value(value, &config->particle_capacity)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "init_rand_max_velocity_per_axis")) {
            if (parse_float_value(value, &config->init_rand_max_velocity_per_axis)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "init_rand_max_mass")) {
            if (parse_float_value(value, &config->init_rand_max_mass)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "gravitational_constant")) {
            if (parse_float_value(value, &config->gravitational_constant)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "epsilon")) {
            if (parse_float_value(value, &config->epsilon)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "base_radius")) {
            if (parse_float_value(value, &config->base_radius)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else if (!strcmp(key, "sim_log_frame_capacity")) {
            if (parse_int_value(value, &config->sim_log_frame_capacity)) {
                fprintf(stderr, "Value malformed at %s:%d (%s)\n", filename, curr_line_num, value);
            }
        }
        else {
            fprintf(stderr, "Invalid key at %s:%d (%s)\n", filename, curr_line_num, key);
        }
    }

    fclose(f);
    return 0;
}

// TODO
// void validate_config(Config* config) {

// }
