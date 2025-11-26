#pragma once

#include "defines.hpp"

struct vec2 {
    union {
        struct {
            f32 x, y;
        };
        struct {
            f32 r, g;
        };
    };
};

struct vec3 {
    union {
        struct {
            f32 x, y, z;
        };
        struct {
            f32 r, g, b;
        };
    };
};

struct vec4 {
    union {
        struct {
            f32 x, y, z, w;
        };
        struct {
            f32 r, g, b, a;
        };
    };
};

struct mat3 {
    union {
        f32 data[9];
        vec3 rows[3];
        struct {
            f32 m00, m01, m02;
            f32 m10, m11, m12;
            f32 m20, m21, m22;
        };
    };
};

struct mat4 {
    union {
        f32 data[16];
        vec4 rows[4];
        struct {
            f32 m00, m01, m02, m03;
            f32 m10, m11, m12, m13;
            f32 m20, m21, m22, m23;
            f32 m30, m31, m32, m33;
        };
    };
};

struct quat {
    f32 w;
    f32 v[3];
};
