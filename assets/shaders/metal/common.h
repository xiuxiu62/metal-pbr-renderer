#ifndef METAL_COMMON_H
#define METAL_COMMON_H

#include <metal_stdlib>
using namespace metal;

constant float PI = 3.141592;
constant float TwoPI = 2.0 * PI;
constant float Epsilon = 0.00001;

// Common helper function used by multiple compute shaders
inline float3 get_sampling_vector(uint3 thread_id, uint output_size) {
    float2 st = float2(thread_id.xy) / float(output_size);
    float2 uv = 2.0 * float2(st.x, 1.0 - st.y) - float2(1.0);

    float3 ret;
    if (thread_id.z == 0)
        ret = float3(1.0, uv.y, -uv.x);
    else if (thread_id.z == 1)
        ret = float3(-1.0, uv.y, uv.x);
    else if (thread_id.z == 2)
        ret = float3(uv.x, 1.0, -uv.y);
    else if (thread_id.z == 3)
        ret = float3(uv.x, -1.0, uv.y);
    else if (thread_id.z == 4)
        ret = float3(uv.x, uv.y, 1.0);
    else
        ret = float3(-uv.x, uv.y, -1.0);

    return normalize(ret);
}

// Compute Van der Corput radical inverse
inline float radical_inverse_VdC(uint bits) {
    bits = (bits << 16u) | (bits >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
    return float(bits) * 2.3283064365386963e-10;
}

inline float2 sample_hammersley(uint i, uint num_samples) {
    return float2(float(i) / float(num_samples), radical_inverse_VdC(i));
}

inline float3 sample_GGX(float u1, float u2, float roughness) {
    float alpha = roughness * roughness;

    float cosTheta = sqrt((1.0 - u2) / (1.0 + (alpha * alpha - 1.0) * u2));
    float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
    float phi = TwoPI * u1;

    return float3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
}

inline float ndf_GGX(float cosLh, float roughness) {
    float alpha = roughness * roughness;
    float alphaSq = alpha * alpha;

    float denom = (cosLh * cosLh) * (alphaSq - 1.0) + 1.0;
    return alphaSq / (PI * denom * denom);
}

inline void compute_basis_vectors(float3 N, thread float3 &S, thread float3 &T) {
    T = cross(N, float3(0.0, 1.0, 0.0));
    T = mix(cross(N, float3(1.0, 0.0, 0.0)), T, step(Epsilon, dot(T, T)));

    T = normalize(T);
    S = normalize(cross(N, T));
}

inline float3 tangent_to_world(float3 v, float3 N, float3 S, float3 T) {
    return S * v.x + T * v.y + N * v.z;
}

#endif // METAL_COMMON_H
