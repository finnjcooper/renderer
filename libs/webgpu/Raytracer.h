#pragma once

#include "Renderer.h"

#include <algorithm>
#include <cstddef>
#include <glm/gtc/matrix_inverse.hpp>

struct alignas(16) GpuRayTriangle {
    float p0[4];
    float p1[4];
    float p2[4];
    float n0[4];
    float n1[4];
    float n2[4];
    float faceNormal[4];
    float uv0[4];
    float uv1[4];
    float uv2[4];
    float diffuse[4];
    float specular[4];
    float params[4];
    float optical[4];
    uint32_t textureInfo[4];
    uint32_t normalMapInfo[4];
};

struct alignas(16) GpuLightSample {
    float positionIntensity[4];
    float colour[4];
};

struct alignas(16) GpuCameraData {
    float origin[4];
    float right[4];
    float up[4];
    float forward[4];
    float viewport[4];
    float counts[4];
    float background[4];
};

inline void writeVec4(
    float destination[4],
    const glm::vec3& value,
    float w = 0.0f
) {
    destination[0] = value.x;
    destination[1] = value.y;
    destination[2] = value.z;
    destination[3] = w;
}

class Raytracer : public Renderer {
public:
    Raytracer(unsigned width, unsigned height) : Renderer(width, height) {
        ready = initialise() && createPipeline();
    }

    void draw(const Scene &scene, const Camera &camera) override;

private:
    wgpu::ShaderModule shaderModule;
    wgpu::RenderPipeline pipeline;
    wgpu::BindGroupLayout bindGroupLayout;
    wgpu::PipelineLayout pipelineLayout;
    wgpu::BindGroup bindGroup;
    wgpu::Buffer triangleBuffer;
    wgpu::Buffer lightBuffer;
    wgpu::Buffer textureBuffer;
    wgpu::Buffer cameraBuffer;
    uint64_t triangleBufferCapacity = 0;
    uint64_t lightBufferCapacity = 0;
    uint64_t textureBufferCapacity = 0;
    bool createPipeline();
    void updateBindGroup();
    void ensureRayBuffers(
        uint64_t triangleBytes,
        uint64_t lightBytes,
        uint64_t textureBytes
    );
};
