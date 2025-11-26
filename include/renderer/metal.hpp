#pragma once

#if !defined(ENABLE_METAL) || !defined(__APPLE__)
#error "Metal renderer can only be enabled on Apple platforms"
#endif

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <QuartzCore/QuartzCore.hpp>

#include "GLFW/glfw3.h"
#include "math.hpp"

struct mesh_buffer {
    MTL::Buffer *vertex_buffer;
    MTL::Buffer *index_buffer;
    u32 element_count;
    u32 vertex_buffer_size;
    u32 index_buffer_size;
};

struct texture {
    MTL::Texture *texture;
    u32 width;
    u32 height;
    u32 levels;
    u32 depth;
};

struct frame_buffer {
    MTL::Texture *color_texture;
    MTL::Texture *depth_stencil_texture;
    u32 width;
    u32 height;
    u32 samples;
};

struct graphics_context {
    GLFWwindow *window;
    MTL::Device *device;
    MTL::CommandQueue *command_queue;
    CA::MetalLayer *metal_layer;
    MTL::Library *library;

    bool init(GLFWwindow *window);
    void deinit();
};

struct transform_uniforms {
    mat4 view_projection_matrix;
    mat4 sky_projection_matrix;
    mat4 scene_rotation_matrix;
};

struct analytical_light {
    vec3 direction;
    f32 _padding0;
    vec3 radiance;
    f32 _padding1;
};

struct shading_uniforms {
    analytical_light lights[3];
    vec3 eye_position[3];
    f32 _padding0;
};

struct pbr_renderer {
    graphics_context &ctx;

    // Libraries

    // Pipelines
    MTL::RenderPipelineState *pbr_pipeline;
    MTL::RenderPipelineState *skybox_pipeline;
    MTL::RenderPipelineState *tonemap_pipeline;
    MTL::ComputePipelineState *equirect_to_cube_pipeline;
    MTL::ComputePipelineState *irradiance_pipeline;
    MTL::ComputePipelineState *specular_pipeline;
    MTL::ComputePipelineState *spBRDF_pipeline;

    // Depth stencil states
    MTL::DepthStencilState *depth_state_enabled;
    MTL::DepthStencilState *depth_state_disabled;

    // Samplers
    MTL::SamplerState *default_sampler;
    MTL::SamplerState *clamped_sampler;

    // Frame resources
    static const u32 MAX_FRAMES_IN_FLIGHT = 3;
    u32 current_frame;
    MTL::Buffer *transform_buffers[MAX_FRAMES_IN_FLIGHT];
    MTL::Buffer *shading_buffers[MAX_FRAMES_IN_FLIGHT];
    frame_buffer frame_buffers[MAX_FRAMES_IN_FLIGHT];

    // Meshes
    mesh_buffer pbr_model;
    mesh_buffer skybox_mesh;

    // Material textures
    texture albedo_texture;
    texture normal_texture;
    texture metalness_texture;
    texture roughness_texture;

    // Environment
    texture env_texture;
    texture irradiance_texture;
    texture specular_brdf_lut;

    bool init();
    void deinit();

    bool create_pipelines();
    bool create_samplers();
    bool create_depth_stencil_states();
    bool create_frame_resources(u32 width, u32 height);

    void render(f32 delta_time);

  private:
    MTL::RenderPipelineState *create_render_pipeline(const char *vertex_proc, const char *fragment_proc,
                                                     MTL::PixelFormat color_format, MTL::PixelFormat depth_format,
                                                     u32 sample_count);
    MTL::ComputePipelineState *create_compute_pipeline(const char *proc);

    texture create_texture_2d(u32 width, u32 height, MTL::PixelFormat format, u32 mip_levels = 1);
    texture create_texture_cube(u32 size, MTL::PixelFormat format, u32 mip_levels = 1);

    frame_buffer create_framebuffer(u32 width, u32 height, u32 samples, MTL::PixelFormat color_format,
                                    MTL::PixelFormat depth_format);
};
