#include "common.h"

kernel void equirect_to_cube(
    texture2d<float, access::sample> input_texture [[texture(0)]],
    texturecube<float, access::write> output_texture [[texture(1)]],
    sampler texture_sampler [[sampler(0)]],
    uint3 thread_id [[thread_position_in_grid]]
) {
    float3 v = get_sampling_vector(thread_id, output_texture.get_width());
    
    // Convert Cartesian direction vector to spherical coordinates
    float phi = atan2(v.z, v.x);
    float theta = acos(v.y);
    
    // Sample equirectangular texture
    float4 color = input_texture.sample(texture_sampler, float2(phi / TwoPI, theta / PI));
    
    // Write out color to output cubemap
    output_texture.write(color, thread_id.xy, thread_id.z);
}
