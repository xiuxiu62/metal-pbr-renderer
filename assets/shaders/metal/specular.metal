#include "common.h"

constant uint NumSamples = 1024;

struct specular_push_constants {
    int level;
    float roughness;
};

kernel void prefilter_specular(
    texturecube<float, access::sample> environment [[texture(0)]],
    texturecube<float, access::write> prefiltered [[texture(1)]],
    constant specular_push_constants& constants [[buffer(0)]],
    sampler texture_sampler [[sampler(0)]],
    uint3 thread_id [[thread_position_in_grid]]
) {
    uint output_size = prefiltered.get_width();
    
    // Early exit for threads beyond texture size
    if (thread_id.x >= output_size || thread_id.y >= output_size) {
        return;
    }
    
    // Solid angle associated with a single cubemap texel at zero mipmap level
    uint input_size = environment.get_width();
    float wt = 4.0 * PI / (6.0 * float(input_size) * float(input_size));
    
    // Compute sampling direction from thread position
    float3 N = get_sampling_vector(thread_id, output_size);
    float3 Lo = N; // Assume zero viewing angle (isotropic reflections)
    
    float3 S, T;
    compute_basis_vectors(N, S, T);
    
    float3 color = float3(0.0);
    float weight = 0.0;
    
    // Convolve environment map using GGX NDF importance sampling
    for (uint i = 0; i < NumSamples; ++i) {
        float2 u = sample_hammersley(i, NumSamples);
        float3 Lh = tangent_to_world(sample_GGX(u.x, u.y, constants.roughness), N, S, T);
        float3 Li = 2.0 * dot(Lo, Lh) * Lh - Lo;
        
        float cosLi = dot(N, Li);
        if (cosLi > 0.0) {
            float cosLh = max(dot(N, Lh), 0.0);
            float pdf = ndf_GGX(cosLh, constants.roughness) * 0.25;
            float ws = 1.0 / (float(NumSamples) * pdf);
            float mip_level = max(0.5 * log2(ws / wt) + 1.0, 0.0);
            
            color += environment.sample(texture_sampler, Li, level(mip_level)).rgb * cosLi;
            weight += cosLi;
        }
    }
    color /= weight;
    
    prefiltered.write(float4(color, 1.0), thread_id.xy, thread_id.z);
}
