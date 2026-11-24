#include "Rasteriser.h"

namespace {

glm::vec3 shadeVertex(
    const Vertex& vertex,
    const ModelTriangle& triangle,
    const Model& model,
    const Scene& scene,
    const Camera& camera
) {
    const Material& material = model.material;
    const glm::vec3 baseColour = material.diffuse;
    if (material.emissive) {
        return glm::clamp(baseColour, glm::vec3(0.0f), glm::vec3(1.0f));
    }

    glm::vec3 normal =
        model.sMode == FLAT ? triangle.normal : vertex.normal;
    const glm::vec3 viewDirection =
        glm::normalize(camera.position - vertex.position);
    if (glm::dot(normal, viewDirection) < 0.0f) {
        normal = -normal;
    }

    glm::vec3 colour = baseColour * material.ambient;
    for (const auto& light : scene.lights) {
        const std::size_t sampleCount =
            std::max<std::size_t>(1, light.samples.size());
        const auto shadeSample = [&](const glm::vec3& position) {
            const glm::vec3 toLight = position - vertex.position;
            const float distanceSquared = glm::dot(toLight, toLight);
            if (distanceSquared <= 0.00001f) {
                return;
            }

            const glm::vec3 lightDirection =
                toLight / std::sqrt(distanceSquared);
            const float diffuseStrength =
                std::max(glm::dot(normal, lightDirection), 0.0f);
            const glm::vec3 reflectedLight =
                glm::reflect(-lightDirection, normal);
            const float specularStrength = std::pow(
                std::max(glm::dot(reflectedLight, viewDirection), 0.0f),
                std::max(material.shininess, 1.0f)
            );
            const float intensity =
                light.intensity / static_cast<float>(sampleCount);
            const float attenuation =
                intensity / (12.5663706f * distanceSquared + 1.0f);

            colour +=
                (diffuseStrength * baseColour +
                 specularStrength * material.specular) *
                light.colour *
                attenuation;
        };

        if (light.samples.empty()) {
            shadeSample(light.position);
        } else {
            for (const auto& sample : light.samples) {
                shadeSample(sample);
            }
        }
    }

    return glm::clamp(colour, glm::vec3(0.0f), glm::vec3(1.0f));
}

}

bool Rasteriser::createPipeline() {
    wgpu::TextureDescriptor depthDescriptor{};
    depthDescriptor.dimension = wgpu::TextureDimension::e2D;
    depthDescriptor.size.width = static_cast<uint32_t>(width);
    depthDescriptor.size.height = static_cast<uint32_t>(height);
    depthDescriptor.size.depthOrArrayLayers = 1;
    depthDescriptor.mipLevelCount = 1;
    depthDescriptor.sampleCount = 1;
    depthDescriptor.format = wgpu::TextureFormat::Depth24Plus;
    depthDescriptor.usage = wgpu::TextureUsage::RenderAttachment;
    depthTexture = device.CreateTexture(&depthDescriptor);
    depthTextureView = depthTexture.CreateView();

    wgpu::ShaderModule shaderModule;
    if (!loadShader("/shaders/rasteriser.wgsl", shaderModule)) {
        return false;
    }

    wgpu::VertexAttribute attributes[2]{};
    attributes[0].format = wgpu::VertexFormat::Float32x3;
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
    primitiveState.topology = wgpu::PrimitiveTopology::TriangleList;
    primitiveState.stripIndexFormat = wgpu::IndexFormat::Undefined;
    primitiveState.frontFace = wgpu::FrontFace::CCW;
    primitiveState.cullMode = wgpu::CullMode::None;

    wgpu::DepthStencilState depthStencilState{};
    depthStencilState.format = wgpu::TextureFormat::Depth24Plus;
    depthStencilState.depthWriteEnabled = wgpu::OptionalBool::True;
    depthStencilState.depthCompare = wgpu::CompareFunction::Less;

    wgpu::MultisampleState multisampleState{};
    multisampleState.count = 1;
    multisampleState.mask = 0xFFFFFFFF;
    multisampleState.alphaToCoverageEnabled = false;

    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.vertex = vertexState;
    descriptor.primitive = primitiveState;
    descriptor.depthStencil = &depthStencilState;
    descriptor.multisample = multisampleState;
    descriptor.fragment = &fragmentState;
    pipeline = device.CreateRenderPipeline(&descriptor);
    return true;
}

void Rasteriser::draw(const Scene &scene, const Camera &camera) {
    if (!ready) {
        return;
    }

    submit(makeVertices(scene, camera), pipeline, &depthTextureView);
}

std::vector<GPUVertex> Rasteriser::makeVertices(
    const Scene& scene,
    const Camera& camera
) const {
    std::vector<GPUVertex> vertices;
    const float canvasScale = static_cast<float>(height) / 2.0f;

    for (const auto& model : scene.models) {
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

            auto makeVertex = [&](const CanvasPoint& point, const Vertex& source) {
                GPUVertex vertex{};
                vertex.position.x = (2.0f * point.x / width) - 1.0f;
                vertex.position.y = 1.0f - (2.0f * point.y / height);
                vertex.position.z =
                    std::clamp(1.0f - point.depth, 0.0f, 1.0f);
                vertex.colour = shadeVertex(
                    source,
                    triangle,
                    model,
                    scene,
                    camera
                );
                return vertex;
            };

            vertices.push_back(makeVertex(a, triangle[0]));
            vertices.push_back(makeVertex(b, triangle[1]));
            vertices.push_back(makeVertex(c, triangle[2]));
        }
    }

    return vertices;
}
