#pragma once

#include "math.hpp"

struct vertex {
    vec3 position;
    vec3 normal;
    vec3 tangent;
    vec3 bitangent;
    vec2 uv0;
};
static_assert(sizeof(vertex) == 14 * sizeof(f32) && alignof(vertex) == 4);

struct face {
    u32 v1, v2, v3;
};
static_assert(sizeof(face) == 3 * sizeof(u32));

struct mesh {
    static const u32 attribute_count = 5;

    vertex *vertices;
    u32 vertex_count;

    face *faces;
    u32 face_count;

    static mesh from_file(const char *path);
    static mesh from_memory(const u8 *data);
};
