#include "common.h"

constant uint NumSamples = 1024;

// Geometry term for Smith's method with GGX
float geometry_smith_GGX(float NdotV, float NdotL, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    
    float ggx1 = NdotV / (NdotV * (1.0 - k) + k);
    float ggx2 = NdotL / (NdotL * (1.0 - k) + k);
    
    return ggx1 * ggx2;
}

kernel void compute_brdf_lut(
    texture2d<float, access::write> brdf_lut [[texture(0)]],
    uint2 thread_id [[thread_position_in_grid]]
) {
    uint width = brdf_lut.get_width();
    uint height = brdf_lut.get_height();
    
    if (thread_id.x >= width || thread_id.y >= height) {
        return;
    }
    
    float NdotV = float(thread_id.x) / float(width);
    float roughness = float(thread_id.y) / float(height);
    
    // Clamp NdotV to avoid divisions by zero
    NdotV = max(NdotV, 0.001);
    
    float3 V = float3(sqrt(1.0 - NdotV * NdotV), 0.0, NdotV);
    float3 N = float3(0.0, 0.0, 1.0);
    
    float A = 0.0;
    float B = 0.0;
    
    for (uint i = 0; i < NumSamples; ++i) {
        float2 u = sample_hammersley(i, NumSamples);  // Added NumSamples parameter
        float3 H = sample_GGX(u.x, u.y, roughness);
        float3 L = 2.0 * dot(V, H) * H - V;
        
        float NdotL = max(L.z, 0.0);
        float NdotH = max(H.z, 0.0);
        float VdotH = max(dot(V, H), 0.0);
        
        if (NdotL > 0.0) {
            float G = geometry_smith_GGX(NdotV, NdotL, roughness);
            float G_Vis = (G * VdotH) / (NdotH * NdotV);
            float Fc = pow(1.0 - VdotH, 5.0);
            
            A += (1.0 - Fc) * G_Vis;
            B += Fc * G_Vis;
        }
    }
    
    A /= float(NumSamples);
    B /= float(NumSamples);
    
    brdf_lut.write(float4(A, B, 0.0, 1.0), thread_id);
}
