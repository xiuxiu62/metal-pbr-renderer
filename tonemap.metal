#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

constant float gamma = 2.2;
constant float exposure = 1.0;
constant float pure_white = 1.0;

// Vertex input for fullscreen quad
struct tonemap_vertex_in {
    float3 position [[attribute(0)]];
    float2 texcoord [[attribute(1)]];
};

// Vertex output / Fragment input
struct tonemap_vertex_out {
    float4 position [[position]];
    float2 texcoord;
};

// Simple passthrough vertex shader for fullscreen quad
vertex tonemap_vertex_out tonemap_vertex_main(
    tonemap_vertex_in in [[stage_in]]
) {
    tonemap_vertex_out out;
    out.position = float4(in.position, 1.0);
    out.texcoord = in.texcoord;
    return out;
}

// Fragment shader with Reinhard tonemapping
fragment float4 tonemap_fragment_main(
    tonemap_vertex_out in [[stage_in]],
    texture2d<float> scene_color [[texture(0)]],
    sampler texture_sampler [[sampler(0)]]
) {
    float3 color = scene_color.sample(texture_sampler, in.texcoord).rgb * exposure;
    
    // Reinhard tonemapping operator.
    // see: "Photographic Tone Reproduction for Digital Images", eq. 4
    float luminance = dot(color, float3(0.2126, 0.7152, 0.0722));
    float mapped_luminance = (luminance * (1.0 + luminance / (pure_white * pure_white))) / (1.0 + luminance);
    
    // Scale color by ratio of average luminances
    float3 mapped_color = (mapped_luminance / luminance) * color;
    
    // Gamma correction
    return float4(pow(mapped_color, float3(1.0 / gamma)), 1.0);
}
