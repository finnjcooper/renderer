#include "Wireframer.h"

bool Wireframer::createPipeline() {
    wgpu::ShaderModule shaderModule;
    if (!loadShader("/shaders/wireframe.wgsl", shaderModule)) {
        return false;
    }

    wgpu::VertexAttribute attributes[2]{};
    attributes[0].format = wgpu::VertexFormat::Float32x2;
    attributes[0].offset = offsetof(GPUVertex, position);
    attributes[0].shaderLocation = 0;
    attributes[1].format = wgpu::VertexFormat::Float32x3;
    attributes[1].offset = offsetof(GPUVertex, colour);
    attributes[1].shaderLocation = 1;

    wgpu::VertexBufferLayout vertexBufferLayout{};
    vertexBufferLayout.arrayStride = sizeof(GPUVertex);
    vertexBufferLayout.stepMode = wgpu::VertexStepMode::Vertex;
    vertexBufferLayout.attributeCount = 2;
    vertexBufferLayout.attributes = attributes;

    wgpu::VertexState vertexState{};
    vertexState.module = shaderModule;
    vertexState.entryPoint = "vertexMain";
    vertexState.bufferCount = 1;
    vertexState.buffers = &vertexBufferLayout;

    wgpu::ColorTargetState colourTarget{};
    colourTarget.format = surfaceFormat;
    colourTarget.writeMask = wgpu::ColorWriteMask::All;

    wgpu::FragmentState fragmentState{};
    fragmentState.module = shaderModule;
    fragmentState.entryPoint = "fragmentMain";
    fragmentState.targetCount = 1;
    fragmentState.targets = &colourTarget;

    wgpu::PrimitiveState primitiveState{};
    primitiveState.topology = wgpu::PrimitiveTopology::LineList;
    primitiveState.stripIndexFormat = wgpu::IndexFormat::Undefined;
    primitiveState.frontFace = wgpu::FrontFace::CCW;
    primitiveState.cullMode = wgpu::CullMode::None;

    wgpu::MultisampleState multisampleState{};
    multisampleState.count = 1;
    multisampleState.mask = 0xFFFFFFFF;
    multisampleState.alphaToCoverageEnabled = false;

    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.vertex = vertexState;
    descriptor.primitive = primitiveState;
    descriptor.multisample = multisampleState;
    descriptor.fragment = &fragmentState;
    pipeline = device.CreateRenderPipeline(&descriptor);
    return true;
}

void Wireframer::draw(const Scene &scene, const Camera &camera) {
    if (!ready) {
        return;
    }

    submit(makeVertices(scene, camera), pipeline);
}

std::vector<GPUVertex> Wireframer::makeVertices(
    const Scene& scene,
    const Camera& camera
) const {
    std::vector<GPUVertex> vertices;
    const float canvasScale = static_cast<float>(height) / 2.0f;

    for (const auto& model : scene.models) {
        const glm::vec3 colour = model.material.diffuse;
        for (const auto& triangle : model.triangles) {
            const CanvasPoint a =
                camera.projectVertex(triangle[0], canvasScale);
            const CanvasPoint b =
                camera.projectVertex(triangle[1], canvasScale);
            const CanvasPoint c =
                camera.projectVertex(triangle[2], canvasScale);

            if (a.depth <= 0.0f ||
                b.depth <= 0.0f ||
                c.depth <= 0.0f) {
                continue;
            }

            auto makeVertex = [&](const CanvasPoint& point) {
                GPUVertex vertex{};
                vertex.position.x = (2.0f * point.x / width) - 1.0f;
                vertex.position.y = 1.0f - (2.0f * point.y / height);
                vertex.position.z = 0.5f;
                vertex.colour = colour;
                return vertex;
            };

            const GPUVertex va = makeVertex(a);
            const GPUVertex vb = makeVertex(b);
            const GPUVertex vc = makeVertex(c);
            vertices.push_back(va);
            vertices.push_back(vb);
            vertices.push_back(vb);
            vertices.push_back(vc);
            vertices.push_back(vc);
            vertices.push_back(va);
        }
    }

    return vertices;
}
