#pragma once

#include "math.hpp"

struct light {
    vec3 direction;
    vec3 radiance;
    bool enabled = false;
};

struct view_settings {
    f32 pitch = 0.0f;
    f32 yaw = 0.0f;
    f32 distance;
    f32 fov;
};

struct scene_settings {
    static const u32 light_count = 3;

    f32 pitch = 0.0f;
    f32 yaw = 0.0f;
    light lights[light_count];
};
