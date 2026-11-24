#pragma once

#include "Renderer.h"

class Wireframer : public Renderer {
public:
    Wireframer(unsigned width, unsigned height) : Renderer(width, height) {
        ready = initialise() && createPipeline();
    }

    void draw(const Scene &scene, const Camera &camera) override;

private:
    wgpu::RenderPipeline pipeline;

    bool createPipeline();
    std::vector<GPUVertex> makeVertices(
        const Scene& scene,
        const Camera& camera
    ) const;
};
