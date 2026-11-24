#pragma once

#include <webgpu/webgpu_cpp.h>
#include <glm/glm.hpp>

#include "Camera.h"
#include "Scene.h"

#include <cstdint>
#include <vector>

struct GPUVertex {
    glm::vec3 position;
    glm::vec3 colour;
};

class Renderer {
public:
    Renderer(unsigned width, unsigned height);
    virtual ~Renderer() = default;

    bool isReady() const;
    virtual void draw(const Scene& scene, const Camera& camera) = 0;

protected:
    unsigned width;
    unsigned height;

    bool ready = false;
    wgpu::Instance instance;
    wgpu::Adapter adapter;
    wgpu::Device device;
    wgpu::Surface surface;

    wgpu::Buffer vertexBuffer;

    wgpu::TextureFormat surfaceFormat = wgpu::TextureFormat::Undefined;
    uint64_t vertexBufferCapacity = 0;

    bool initialise();
    bool loadShader(const char* path, wgpu::ShaderModule &shaderModule);
    void ensureVertexBuffer(uint64_t requiredBytes);
    void submit(
        const std::vector<GPUVertex>& vertices,
        const wgpu::RenderPipeline& pipeline,
        const wgpu::TextureView* depthTextureView = nullptr
    );
    void submit(
        const wgpu::RenderPipeline& pipeline,
        const wgpu::BindGroup& bindGroup
    );

private:
    bool adapterReady = false;
    bool deviceReady = false;

    bool createDevice();
    bool configureSurface();
    void submitFrame(
        const wgpu::RenderPipeline& pipeline,
        uint32_t vertexCount,
        const wgpu::BindGroup* bindGroup,
        const wgpu::TextureView* depthTextureView
    );
};
