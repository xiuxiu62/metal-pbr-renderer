#include "renderer/metal.hpp"

#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <cstring>
#include <objc/message.h>
#include <objc/runtime.h>
#include <sys/stat.h>

#define fail(fmt, ...)                                                                                                 \
    fprintf(stderr, fmt, ##__VA_ARGS__);                                                                               \
    return false

static bool file_exists(const char *path) {
    struct stat buffer;
    return (stat(path, &buffer) == 0);
}

bool graphics_context::init(GLFWwindow *window) {
    this->window = window;

    // Create Metal device
    device = MTL::CreateSystemDefaultDevice();
    if (!device) {
        fail("Failed to create Metal device\n");
    }

    // Create command queue
    command_queue = device->newCommandQueue();
    if (!command_queue) {
        fail("Failed to create command queue\n");
    }

    // Get the NSWindow from GLFW
    void *ns_window = glfwGetCocoaWindow(window);
    if (!ns_window) {
        fail("Failed to get native window handle\n");
    }

    // Use Objective-C runtime to setup Metal layer
    id CAMetalLayerClass = (id)objc_getClass("CAMetalLayer");
    if (!CAMetalLayerClass) {
        fail("Failed to get CAMetalLayer class\n");
    }

    id layer = ((id(*)(id, SEL))objc_msgSend)(CAMetalLayerClass, sel_registerName("layer"));
    if (!layer) {
        fail("Failed to create Metal layer\n");
    }

    // Set properties using runtime
    ((void (*)(id, SEL, id))objc_msgSend)(layer, sel_registerName("setDevice:"), (id)device);
    ((void (*)(id, SEL, unsigned long))objc_msgSend)(layer, sel_registerName("setPixelFormat:"), 80);
    ((void (*)(id, SEL, bool))objc_msgSend)(layer, sel_registerName("setFramebufferOnly:"), false);

    // Get content view and set layer
    id content_view = ((id(*)(id, SEL))objc_msgSend)((id)ns_window, sel_registerName("contentView"));
    ((void (*)(id, SEL, id))objc_msgSend)(content_view, sel_registerName("setLayer:"), layer);
    ((void (*)(id, SEL, bool))objc_msgSend)(content_view, sel_registerName("setWantsLayer:"), true);

    metal_layer = (CA::MetalLayer *)layer;

    // Try multiple paths for shader library
    const char *shader_paths[] = {
        "shaders/metal/shaders.metallib",
        "../shaders/metal/shaders.metallib",
        "build/shaders/metal/shaders.metallib",
        "../../shaders/metal/shaders.metallib",
    };

    NS::Error *error = nullptr;
    library = nullptr;

    printf("Searching for shader library...\n");
    for (const char *path : shader_paths) {
        printf("  Checking: %s ... ", path);

        if (!file_exists(path)) {
            printf("not found\n");
            continue;
        }

        printf("exists, loading... ");

        NS::String *library_path = NS::String::string(path, NS::UTF8StringEncoding);
        library = device->newLibrary(library_path, &error);
        library_path->release();

        if (library) {
            printf("success!\n");
            printf("Loaded shader library from: %s\n", path);
            break;
        } else {
            printf("failed\n");
            if (error) {
                printf("    Error: %s\n", error->localizedDescription()->utf8String());
            }
        }
    }

    if (!library) {
        fprintf(stderr, "\nFailed to load shader library from any of these paths:\n");
        for (const char *path : shader_paths) {
            fprintf(stderr, "  - %s (%s)\n", path, file_exists(path) ? "exists" : "not found");
        }
        if (error) {
            fprintf(stderr, "Last error: %s\n", error->localizedDescription()->utf8String());
        }
        fail("\nShader library not found. Please run from the correct directory.\n");
    }

    // List available shader functions for debugging
    printf("\nAvailable shader functions in library:\n");
    NS::Array *function_names = library->functionNames();
    for (NS::UInteger i = 0; i < function_names->count(); i++) {
        NS::String *name = (NS::String *)function_names->object(i);
        printf("  - %s\n", name->utf8String());
    }
    printf("\n");

    printf("Metal device: %s\n", device->name()->utf8String());
    printf("Graphics context initialized successfully\n");

    return true;
}

void graphics_context::deinit() {
    printf("Cleaning up graphics context...\n");

    if (library) {
        library->release();
        library = nullptr;
    }

    if (command_queue) {
        command_queue->release();
        command_queue = nullptr;
    }

    metal_layer = nullptr;

    if (device) {
        device->release();
        device = nullptr;
    }

    window = nullptr;

    printf("Graphics context cleaned up\n");
}

bool pbr_renderer::init() {
    printf("Initializing PBR renderer...\n");

    current_frame = 0;

    if (!create_depth_stencil_states()) {
        fprintf(stderr, "Failed to create depth stencil states\n");
        return false;
    }

    if (!create_samplers()) {
        fprintf(stderr, "Failed to create samplers\n");
        return false;
    }

    if (!create_pipelines()) {
        fprintf(stderr, "Failed to create pipelines\n");
        return false;
    }

    int width, height;
    glfwGetFramebufferSize(ctx.window, &width, &height);

    if (!create_frame_resources(width, height)) {
        fprintf(stderr, "Failed to create frame resources\n");
        return false;
    }

    printf("PBR renderer initialized successfully\n");

    return true;
}

void pbr_renderer::deinit() {
    printf("Cleaning up PBR renderer...\n");

    if (pbr_pipeline) pbr_pipeline->release();
    if (skybox_pipeline) skybox_pipeline->release();
    if (tonemap_pipeline) tonemap_pipeline->release();
    if (equirect_to_cube_pipeline) equirect_to_cube_pipeline->release();
    if (irradiance_pipeline) irradiance_pipeline->release();
    if (specular_pipeline) specular_pipeline->release();
    if (spBRDF_pipeline) spBRDF_pipeline->release();

    if (depth_state_enabled) depth_state_enabled->release();
    if (depth_state_disabled) depth_state_disabled->release();

    if (default_sampler) default_sampler->release();
    if (clamped_sampler) clamped_sampler->release();

    for (u32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        if (transform_buffers[i]) transform_buffers[i]->release();
        if (shading_buffers[i]) shading_buffers[i]->release();
        if (frame_buffers[i].color_texture) frame_buffers[i].color_texture->release();
        if (frame_buffers[i].depth_stencil_texture) frame_buffers[i].depth_stencil_texture->release();
    }

    printf("PBR renderer cleaned up\n");
}

bool pbr_renderer::create_depth_stencil_states() {
    printf("Creating depth stencil states...\n");

    MTL::DepthStencilDescriptor *desc = MTL::DepthStencilDescriptor::alloc()->init();
    desc->setDepthCompareFunction(MTL::CompareFunctionLess);
    desc->setDepthWriteEnabled(true);
    depth_state_enabled = ctx.device->newDepthStencilState(desc);
    desc->release();

    if (!depth_state_enabled) {
        return false;
    }

    desc = MTL::DepthStencilDescriptor::alloc()->init();
    desc->setDepthCompareFunction(MTL::CompareFunctionAlways);
    desc->setDepthWriteEnabled(false);
    depth_state_disabled = ctx.device->newDepthStencilState(desc);
    desc->release();

    if (!depth_state_disabled) {
        return false;
    }

    printf("Depth stencil states created\n");
    return true;
}

bool pbr_renderer::create_samplers() {
    printf("Creating samplers...\n");

    MTL::SamplerDescriptor *desc = MTL::SamplerDescriptor::alloc()->init();
    desc->setMinFilter(MTL::SamplerMinMagFilterLinear);
    desc->setMagFilter(MTL::SamplerMinMagFilterLinear);
    desc->setMipFilter(MTL::SamplerMipFilterLinear);
    desc->setMaxAnisotropy(16);
    desc->setSAddressMode(MTL::SamplerAddressModeRepeat);
    desc->setTAddressMode(MTL::SamplerAddressModeRepeat);
    desc->setRAddressMode(MTL::SamplerAddressModeRepeat);
    default_sampler = ctx.device->newSamplerState(desc);
    desc->release();

    if (!default_sampler) {
        return false;
    }

    desc = MTL::SamplerDescriptor::alloc()->init();
    desc->setMinFilter(MTL::SamplerMinMagFilterLinear);
    desc->setMagFilter(MTL::SamplerMinMagFilterLinear);
    desc->setMipFilter(MTL::SamplerMipFilterLinear);
    desc->setSAddressMode(MTL::SamplerAddressModeClampToEdge);
    desc->setTAddressMode(MTL::SamplerAddressModeClampToEdge);
    desc->setRAddressMode(MTL::SamplerAddressModeClampToEdge);
    clamped_sampler = ctx.device->newSamplerState(desc);
    desc->release();

    if (!clamped_sampler) {
        return false;
    }

    printf("Samplers created\n");
    return true;
}

bool pbr_renderer::create_pipelines() {
    printf("Creating render pipelines...\n");

    pbr_pipeline = create_render_pipeline("vertex_main", "fragment_main", MTL::PixelFormatRGBA16Float,
                                          MTL::PixelFormatDepth32Float, 1);

    if (!pbr_pipeline) {
        fprintf(stderr, "Failed to create PBR pipeline\n");
        return false;
    }

    skybox_pipeline = create_render_pipeline("skybox_vertex_main", "skybox_fragment_main", MTL::PixelFormatRGBA16Float,
                                             MTL::PixelFormatDepth32Float, 1);

    if (!skybox_pipeline) {
        fprintf(stderr, "Failed to create skybox pipeline\n");
        return false;
    }

    tonemap_pipeline = create_render_pipeline("skybox_vertex_main", "skybox_fragment_main", MTL::PixelFormatBGRA8Unorm,
                                              MTL::PixelFormatInvalid, 1);

    if (!tonemap_pipeline) {
        fprintf(stderr, "Failed to create tonemap pipeline\n");
        return false;
    }

    printf("Creating compute pipelines...\n");

    equirect_to_cube_pipeline = create_compute_pipeline("equirect_to_cube");
    if (!equirect_to_cube_pipeline) {
        fprintf(stderr, "Failed to create equirect_to_cube pipeline\n");
        return false;
    }

    irradiance_pipeline = create_compute_pipeline("compute_irradiance");
    if (!irradiance_pipeline) {
        fprintf(stderr, "Failed to create irradiance pipeline\n");
        return false;
    }

    specular_pipeline = create_compute_pipeline("prefilter_specular");
    if (!specular_pipeline) {
        fprintf(stderr, "Failed to create specular pipeline\n");
        return false;
    }

    spBRDF_pipeline = create_compute_pipeline("compute_brdf_lut");
    if (!spBRDF_pipeline) {
        fprintf(stderr, "Failed to create spBRDF pipeline\n");
        return false;
    }

    printf("All pipelines created successfully\n");
    return true;
}

MTL::RenderPipelineState *pbr_renderer::create_render_pipeline(const char *vertex_fn, const char *fragment_fn,
                                                               MTL::PixelFormat color_format,
                                                               MTL::PixelFormat depth_format, u32 sample_count) {
    NS::Error *error = nullptr;

    NS::String *vert_name = NS::String::string(vertex_fn, NS::UTF8StringEncoding);
    NS::String *frag_name = NS::String::string(fragment_fn, NS::UTF8StringEncoding);

    MTL::Function *vertex_function = ctx.library->newFunction(vert_name);
    MTL::Function *fragment_function = ctx.library->newFunction(frag_name);

    vert_name->release();
    frag_name->release();

    if (!vertex_function) {
        fprintf(stderr, "Failed to load vertex function: %s\n", vertex_fn);
        return nullptr;
    }

    if (!fragment_function) {
        fprintf(stderr, "Failed to load fragment function: %s\n", fragment_fn);
        vertex_function->release();
        return nullptr;
    }

    MTL::RenderPipelineDescriptor *desc = MTL::RenderPipelineDescriptor::alloc()->init();
    desc->setVertexFunction(vertex_function);
    desc->setFragmentFunction(fragment_function);
    desc->colorAttachments()->object(0)->setPixelFormat(color_format);

    if (depth_format != MTL::PixelFormatInvalid) {
        desc->setDepthAttachmentPixelFormat(depth_format);
    }

    desc->setSampleCount(sample_count);

    MTL::VertexDescriptor *vertex_desc = MTL::VertexDescriptor::alloc()->init();

    if (strcmp(vertex_fn, "vertex_main") == 0) {
        // PBR model vertex layout
        vertex_desc->attributes()->object(0)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(0)->setOffset(0);
        vertex_desc->attributes()->object(0)->setBufferIndex(0);

        vertex_desc->attributes()->object(1)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(1)->setOffset(12);
        vertex_desc->attributes()->object(1)->setBufferIndex(0);

        vertex_desc->attributes()->object(2)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(2)->setOffset(24);
        vertex_desc->attributes()->object(2)->setBufferIndex(0);

        vertex_desc->attributes()->object(3)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(3)->setOffset(36);
        vertex_desc->attributes()->object(3)->setBufferIndex(0);

        vertex_desc->attributes()->object(4)->setFormat(MTL::VertexFormatFloat2);
        vertex_desc->attributes()->object(4)->setOffset(48);
        vertex_desc->attributes()->object(4)->setBufferIndex(0);

        vertex_desc->layouts()->object(0)->setStride(56);
        vertex_desc->layouts()->object(0)->setStepFunction(MTL::VertexStepFunctionPerVertex);

    } else if (strcmp(vertex_fn, "skybox_vertex_main") == 0) {
        // Skybox vertex layout
        vertex_desc->attributes()->object(0)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(0)->setOffset(0);
        vertex_desc->attributes()->object(0)->setBufferIndex(0);

        vertex_desc->layouts()->object(0)->setStride(12);
        vertex_desc->layouts()->object(0)->setStepFunction(MTL::VertexStepFunctionPerVertex);

    } else if (strcmp(vertex_fn, "tonemap_vertex_main") == 0) {
        // Tonemap fullscreen quad
        vertex_desc->attributes()->object(0)->setFormat(MTL::VertexFormatFloat3);
        vertex_desc->attributes()->object(0)->setOffset(0);
        vertex_desc->attributes()->object(0)->setBufferIndex(0);

        vertex_desc->attributes()->object(1)->setFormat(MTL::VertexFormatFloat2);
        vertex_desc->attributes()->object(1)->setOffset(12);
        vertex_desc->attributes()->object(1)->setBufferIndex(0);

        vertex_desc->layouts()->object(0)->setStride(20);
        vertex_desc->layouts()->object(0)->setStepFunction(MTL::VertexStepFunctionPerVertex);
    }

    desc->setVertexDescriptor(vertex_desc);

    MTL::RenderPipelineState *pipeline = ctx.device->newRenderPipelineState(desc, &error);

    vertex_desc->release();
    desc->release();
    vertex_function->release();
    fragment_function->release();

    if (!pipeline && error) {
        fprintf(stderr, "Failed to create render pipeline '%s/%s': %s\n", vertex_fn, fragment_fn,
                error->localizedDescription()->utf8String());
    }

    return pipeline;
}

MTL::ComputePipelineState *pbr_renderer::create_compute_pipeline(const char *function_name) {
    NS::Error *error = nullptr;

    NS::String *func_name = NS::String::string(function_name, NS::UTF8StringEncoding);
    MTL::Function *compute_fn = ctx.library->newFunction(func_name);
    func_name->release();

    if (!compute_fn) {
        fprintf(stderr, "Failed to load compute function: %s\n", function_name);
        return nullptr;
    }

    MTL::ComputePipelineState *pipeline = ctx.device->newComputePipelineState(compute_fn, &error);
    compute_fn->release();

    if (!pipeline && error) {
        fprintf(stderr, "Failed to create compute pipeline '%s': %s\n", function_name,
                error->localizedDescription()->utf8String());
    }

    return pipeline;
}

bool pbr_renderer::create_frame_resources(u32 width, u32 height) {
    printf("Creating frame resources (%ux%u)...\n", width, height);

    for (u32 i = 0; i < MAX_FRAMES_IN_FLIGHT; i++) {
        transform_buffers[i] = ctx.device->newBuffer(sizeof(transform_uniforms), MTL::ResourceStorageModeShared);

        if (!transform_buffers[i]) {
            fprintf(stderr, "Failed to create transform buffer %u\n", i);
            return false;
        }

        shading_buffers[i] = ctx.device->newBuffer(sizeof(shading_uniforms), MTL::ResourceStorageModeShared);

        if (!shading_buffers[i]) {
            fprintf(stderr, "Failed to create shading buffer %u\n", i);
            return false;
        }

        frame_buffers[i] =
            create_framebuffer(width, height, 1, MTL::PixelFormatRGBA16Float, MTL::PixelFormatDepth32Float);

        if (!frame_buffers[i].color_texture) {
            fprintf(stderr, "Failed to create framebuffer %u\n", i);
            return false;
        }
    }

    printf("Frame resources created\n");
    return true;
}

frame_buffer pbr_renderer::create_framebuffer(u32 width, u32 height, u32 samples, MTL::PixelFormat color_format,
                                              MTL::PixelFormat depth_format) {
    frame_buffer fb = {};
    fb.width = width;
    fb.height = height;
    fb.samples = samples;

    MTL::TextureDescriptor *desc = MTL::TextureDescriptor::alloc()->init();
    desc->setTextureType(MTL::TextureType2D);
    desc->setWidth(width);
    desc->setHeight(height);
    desc->setPixelFormat(color_format);
    desc->setUsage(MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead);
    desc->setStorageMode(MTL::StorageModePrivate);
    desc->setSampleCount(samples);

    fb.color_texture = ctx.device->newTexture(desc);
    desc->release();

    if (!fb.color_texture) {
        return fb;
    }

    if (depth_format != MTL::PixelFormatInvalid) {
        desc = MTL::TextureDescriptor::alloc()->init();
        desc->setTextureType(MTL::TextureType2D);
        desc->setWidth(width);
        desc->setHeight(height);
        desc->setPixelFormat(depth_format);
        desc->setUsage(MTL::TextureUsageRenderTarget);
        desc->setStorageMode(MTL::StorageModePrivate);
        desc->setSampleCount(samples);

        fb.depth_stencil_texture = ctx.device->newTexture(desc);
        desc->release();
    }

    return fb;
}

void pbr_renderer::render(float delta_time) {
    // TODO: Implement rendering
}
