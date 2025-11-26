#include "common.h"

constant int LIGHT_COUNT = 3;

// Constant normal incidence Fresnel factor for all dielectrics.
constant float3 Fdielectric = float3(0.04);

struct vertex_in {
	float3 position  [[attribute(0)]];
	float3 normal    [[attribute(1)]];
	float3 tangent   [[attribute(2)]];
	float3 bitangent [[attribute(3)]];
	float2 uv0       [[attribute(4)]];
};

struct vertex_out {
	float4 position [[position]];
	float3 world_position;
	float2 uv0;
	float3 tangent;
	float3 bitangent;
	float3 normal;
};

struct transform_uniforms {
	float4x4 view_projection_matrix;
	float4x4 sky_projection_matrix;
	float4x4 scene_rotation_matrix;
};

struct analytical_light {
	float3 direction;
	float3 radiance;
};

struct shading_uniforms {
	analytical_light lights[LIGHT_COUNT];
	float3 eye_position;
};

// GGX/Trowbridge-Reitz normal distribution function.
// Uses Disney's reparametrization of alpha = roughness^2.
float ndfGGX(float cosLh, float roughness) {
    float alpha = roughness * roughness;
    float alphaSq = alpha * alpha;
    
    float denom = (cosLh * cosLh) * (alphaSq - 1.0) + 1.0;
    return alphaSq / (PI * denom * denom);
}

// Single term for separable Schlick-GGX below.
float gaSchlickG1(float cosTheta, float k) {
    return cosTheta / (cosTheta * (1.0 - k) + k);
}

// Schlick-GGX approximation of geometric attenuation function using Smith's method.
float gaSchlickGGX(float cosLi, float cosLo, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0; // Epic suggests using this roughness remapping for analytic lights.
    return gaSchlickG1(cosLi, k) * gaSchlickG1(cosLo, k);
}

// Schlick's approximation of the Fresnel factor.
float3 fresnelSchlick(float3 F0, float cosTheta) {
    return F0 + (float3(1.0) - F0) * pow(1.0 - cosTheta, 5.0);
}

vertex vertex_out vertex_main(
	vertex_in in [[stage_in]],
	constant transform_uniforms &uniforms [[buffer(0)]]
) {
	vertex_out out;

	out.world_position = (uniforms.scene_rotation_matrix * float4(in.position, 1.0)).xyz;

	// Flip Y for texture sampling (Metal convention)
	out.uv0 = float2(in.uv0.x, 1.0 - in.uv0.y);

	float3x3 rotation_matrix = float3x3(uniforms.scene_rotation_matrix[0].xyz,
										 uniforms.scene_rotation_matrix[1].xyz,
										 uniforms.scene_rotation_matrix[2].xyz);

	out.tangent   = rotation_matrix * in.tangent;
	out.bitangent = rotation_matrix * in.bitangent;
	out.normal    = rotation_matrix * in.normal;

	// Transform to clip space
	out.position = uniforms.view_projection_matrix * uniforms.scene_rotation_matrix * float4(in.position, 1.0); 

	return out;
}

fragment float4 fragment_main(
	vertex_out in [[stage_in]],	
	constant shading_uniforms &shading [[buffer(1)]],
	texture2d<float> albedo_texture [[texture(0)]],
	texture2d<float> normal_texture [[texture(1)]],
	texture2d<float> metalness_texture [[texture(2)]],
	texture2d<float> roughness_texture [[texture(3)]],
	texturecube<float> specular_texture [[texture(4)]],
	texturecube<float> irradiance_texture [[texture(5)]],
	texture2d<float> specularBRDF_LUT [[texture(6)]],
	sampler texture_sampler [[sampler(0)]]
) {
	float3 albedo = albedo_texture.sample(texture_sampler, in.uv0).rgb;
	float metalness = metalness_texture.sample(texture_sampler, in.uv0).r;
    float roughness = roughness_texture.sample(texture_sampler, in.uv0).r;

	// Outgoing light direction (vector from world-space fragment position to the "eye").
    float3 Lo = normalize(shading.eye_position - in.world_position);
    
    // Get current fragment's normal and transform to world space.
    float3 N = normalize(2.0 * normal_texture.sample(texture_sampler, in.uv0).rgb - 1.0);
    float3x3 tangent_basis = float3x3(in.tangent, in.bitangent, in.normal);
    N = normalize(tangent_basis * N);
    
    // Angle between surface normal and outgoing light direction.
    float cosLo = max(0.0, dot(N, Lo));
    
    // Specular reflection vector.
    float3 Lr = 2.0 * cosLo * N - Lo;
    
    // Fresnel reflectance at normal incidence (for metals use albedo color).
    float3 F0 = mix(Fdielectric, albedo, metalness);
    
    // Direct lighting calculation for analytical lights.
    float3 direct_lighting = float3(0.0);
    for (int i = 0; i < LIGHT_COUNT; ++i)
    {
        float3 Li = -shading.lights[i].direction;
        float3 Lradiance = shading.lights[i].radiance;
        
        // Half-vector between Li and Lo.
        float3 Lh = normalize(Li + Lo);
        
        // Calculate angles between surface normal and various light vectors.
        float cosLi = max(0.0, dot(N, Li));
        float cosLh = max(0.0, dot(N, Lh));
        
        // Calculate Fresnel term for direct lighting.
        float3 F = fresnelSchlick(F0, max(0.0, dot(Lh, Lo)));
        // Calculate normal distribution for specular BRDF.
        float D = ndfGGX(cosLh, roughness);
        // Calculate geometric attenuation for specular BRDF.
        float G = gaSchlickGGX(cosLi, cosLo, roughness);
        
        // Diffuse scattering happens due to light being refracted multiple times by a dielectric medium.
        // Metals on the other hand either reflect or absorb energy, so diffuse contribution is always zero.
        // To be energy conserving we must scale diffuse BRDF contribution based on Fresnel factor & metalness.
        float3 kd = mix(float3(1.0) - F, float3(0.0), metalness);
        
        // Lambert diffuse BRDF.
        // We don't scale by 1/PI for lighting & material units to be more convenient.
        float3 diffuseBRDF = kd * albedo;
        
        // Cook-Torrance specular microfacet BRDF.
        float3 specularBRDF = (F * D * G) / max(Epsilon, 4.0 * cosLi * cosLo);
        
        // Total contribution for this light.
        direct_lighting += (diffuseBRDF + specularBRDF) * Lradiance * cosLi;
    }
    
    // Ambient lighting (IBL).
    float3 ambient_lighting;
    {
        // Sample diffuse irradiance at normal direction.
        float3 irradiance = irradiance_texture.sample(texture_sampler, N).rgb;
        
        // Calculate Fresnel term for ambient lighting.
        float3 F = fresnelSchlick(F0, cosLo);
        
        // Get diffuse contribution factor (as with direct lighting).
        float3 kd = mix(float3(1.0) - F, float3(0.0), metalness);
        
        // Irradiance map contains exitant radiance assuming Lambertian BRDF.
        float3 diffuseIBL = kd * albedo * irradiance;
        
        // Sample pre-filtered specular reflection environment at correct mipmap level.
        float specular_texture_levels = specular_texture.get_num_mip_levels();
        float3 specular_irradiance = specular_texture.sample(texture_sampler, Lr, level(roughness * specular_texture_levels)).rgb;
        
        // Split-sum approximation factors for Cook-Torrance specular BRDF.
        float2 specularBRDF = specularBRDF_LUT.sample(texture_sampler, float2(cosLo, roughness)).rg;
        
        // Total specular IBL contribution.
        float3 specularIBL = (F0 * specularBRDF.x + specularBRDF.y) * specular_irradiance;
        
        // Total ambient lighting contribution.
        ambient_lighting = diffuseIBL + specularIBL;
    }
    
    // Final fragment color.
    return float4(direct_lighting + ambient_lighting, 1.0);
}
