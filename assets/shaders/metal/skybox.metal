#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

// Vertex input structure
struct skybox_vertex_in {
    float3 position [[attribute(0)]];
};

// Vertex output / Fragment input structure
struct skybox_vertex_out {
    float4 position [[position]];
    float3 local_position;
};

// Transform uniforms (shared with main PBR shader)
struct transform_uniforms {
    float4x4 view_projection_matrix;
    float4x4 sky_projection_matrix;
    float4x4 scene_rotation_matrix;
};

// Vertex shader
vertex skybox_vertex_out skybox_vertex_main(
    skybox_vertex_in in [[stage_in]],
    constant transform_uniforms& uniforms [[buffer(0)]]
) {
    skybox_vertex_out out;
    
    out.local_position = in.position.xyz;
    out.position = uniforms.sky_projection_matrix * float4(in.position, 1.0);
    
    return out;
}

// Fragment shader
fragment float4 skybox_fragment_main(
    skybox_vertex_out in [[stage_in]],
    texturecube<float> env_texture [[texture(0)]],
    sampler texture_sampler [[sampler(0)]]
) {
    float3 env_vector = normalize(in.local_position);
    return env_texture.sample(texture_sampler, env_vector, level(0));
}
