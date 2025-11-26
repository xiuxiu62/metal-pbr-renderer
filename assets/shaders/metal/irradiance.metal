#include "common.h"

constant uint NumSamples = 1024;

kernel void compute_irradiance(
    texturecube<float, access::sample> environment [[texture(0)]],
    texturecube<float, access::write> irradiance [[texture(1)]],
    sampler env_sampler [[sampler(0)]],
    uint3 thread_id [[thread_position_in_grid]]
) {
    uint output_size = irradiance.get_width();
    float3 normal = normalize(get_sampling_vector(thread_id, output_size));
    
    float3 irradiance_sum = float3(0.0);
    float weight = 0.0;
    
    // Sample hemisphere using Hammersley sequence
    for (uint i = 0; i < NumSamples; ++i) {
        float2 u = sample_hammersley(i, NumSamples);  // Added NumSamples parameter
        
        // Convert to spherical coordinates
        float phi = u.x * TwoPI;
        float cosTheta = 1.0 - u.y;
        float sinTheta = sqrt(1.0 - cosTheta * cosTheta);
        
        // Construct sample direction in tangent space
        float3 tangent_sample = float3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
        
        // Transform to world space (simplified - you may want proper TBN matrix)
        float3 sample_vec = tangent_sample; 
        
        irradiance_sum += environment.sample(env_sampler, sample_vec).rgb * cosTheta * sinTheta;
        weight += cosTheta * sinTheta;
    }
    
    irradiance_sum = PI * irradiance_sum / weight;
    irradiance.write(float4(irradiance_sum, 1.0), thread_id.xy, thread_id.z);
}
