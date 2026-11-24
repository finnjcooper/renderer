#pragma once

#include "Renderer.h"

#include <algorithm>
#include <cstddef>
#include <cmath>

class Rasteriser : public Renderer {
public:
    Rasteriser(unsigned width, unsigned height) : Renderer(width, height) {
        ready = initialise() && createPipeline();
    }

    void draw(const Scene &scene, const Camera &camera) override;

private:
    wgpu::RenderPipeline pipeline;
    wgpu::Texture depthTexture;
    wgpu::TextureView depthTextureView;
    bool createPipeline();
    std::vector<GPUVertex> makeVertices(
        const Scene& scene,
        const Camera& camera
    ) const;
};
