#include "Raytracer.h"

bool Raytracer::createPipeline() {
    if (!loadShader("/shaders/raytrace.wgsl", shaderModule)) {
        return false;
    }

    wgpu::BindGroupLayoutEntry layoutEntries[4]{};
    layoutEntries[0].binding = 0;
    layoutEntries[0].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[0].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    layoutEntries[1].binding = 1;
    layoutEntries[1].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[1].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    layoutEntries[2].binding = 2;
    layoutEntries[2].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[2].buffer.type = wgpu::BufferBindingType::Uniform;
    layoutEntries[3].binding = 3;
    layoutEntries[3].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[3].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;

    wgpu::BindGroupLayoutDescriptor bindGroupLayoutDescriptor{};
    bindGroupLayoutDescriptor.entryCount = 4;
    bindGroupLayoutDescriptor.entries = layoutEntries;
    bindGroupLayout =
        device.CreateBindGroupLayout(&bindGroupLayoutDescriptor);

    wgpu::PipelineLayoutDescriptor pipelineLayoutDescriptor{};
    pipelineLayoutDescriptor.bindGroupLayoutCount = 1;
    pipelineLayoutDescriptor.bindGroupLayouts = &bindGroupLayout;
    pipelineLayout = device.CreatePipelineLayout(&pipelineLayoutDescriptor);

    triangleBufferCapacity = 256;
    lightBufferCapacity = 256;

    wgpu::BufferDescriptor triangleBufferDescriptor{};
    triangleBufferDescriptor.size = triangleBufferCapacity;
    triangleBufferDescriptor.usage =
        wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
    triangleBuffer = device.CreateBuffer(&triangleBufferDescriptor);

    wgpu::BufferDescriptor lightBufferDescriptor{};
    lightBufferDescriptor.size = lightBufferCapacity;
    lightBufferDescriptor.usage =
        wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
    lightBuffer = device.CreateBuffer(&lightBufferDescriptor);

    textureBufferCapacity = 256;
    wgpu::BufferDescriptor textureBufferDescriptor{};
    textureBufferDescriptor.size = textureBufferCapacity;
    textureBufferDescriptor.usage =
        wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
    textureBuffer = device.CreateBuffer(&textureBufferDescriptor);

    wgpu::BufferDescriptor cameraBufferDescriptor{};
    cameraBufferDescriptor.size = sizeof(GpuCameraData);
    cameraBufferDescriptor.usage =
        wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
    cameraBuffer = device.CreateBuffer(&cameraBufferDescriptor);
    updateBindGroup();

    wgpu::VertexState vertexState{};
    vertexState.module = shaderModule;
    vertexState.entryPoint = "vertexMain";
    vertexState.bufferCount = 0;
    vertexState.buffers = nullptr;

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

    wgpu::MultisampleState multisampleState{};
    multisampleState.count = 1;
    multisampleState.mask = 0xFFFFFFFF;
    multisampleState.alphaToCoverageEnabled = false;

    wgpu::RenderPipelineDescriptor descriptor{};
    descriptor.layout = pipelineLayout;
    descriptor.vertex = vertexState;
    descriptor.primitive = primitiveState;
    descriptor.multisample = multisampleState;
    descriptor.fragment = &fragmentState;
    pipeline = device.CreateRenderPipeline(&descriptor);
    return true;
}

void Raytracer::updateBindGroup() {
    wgpu::BindGroupEntry entries[4]{};
    entries[0].binding = 0;
    entries[0].buffer = triangleBuffer;
    entries[0].offset = 0;
    entries[0].size = triangleBufferCapacity;
    entries[1].binding = 1;
    entries[1].buffer = lightBuffer;
    entries[1].offset = 0;
    entries[1].size = lightBufferCapacity;
    entries[2].binding = 2;
    entries[2].buffer = cameraBuffer;
    entries[2].offset = 0;
    entries[2].size = sizeof(GpuCameraData);
    entries[3].binding = 3;
    entries[3].buffer = textureBuffer;
    entries[3].offset = 0;
    entries[3].size = textureBufferCapacity;

    wgpu::BindGroupDescriptor descriptor{};
    descriptor.layout = bindGroupLayout;
    descriptor.entryCount = 4;
    descriptor.entries = entries;
    bindGroup = device.CreateBindGroup(&descriptor);
}

void Raytracer::ensureRayBuffers(
    uint64_t triangleBytes,
    uint64_t lightBytes,
    uint64_t textureBytes
) {
    bool buffersChanged = false;

    if (triangleBytes > triangleBufferCapacity) {
        uint64_t capacity = triangleBufferCapacity;
        while (capacity < triangleBytes) {
            capacity *= 2;
        }

        wgpu::BufferDescriptor descriptor{};
        descriptor.size = capacity;
        descriptor.usage =
            wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
        triangleBuffer = device.CreateBuffer(&descriptor);
        triangleBufferCapacity = capacity;
        buffersChanged = true;
    }

    if (lightBytes > lightBufferCapacity) {
        uint64_t capacity = lightBufferCapacity;
        while (capacity < lightBytes) {
            capacity *= 2;
        }

        wgpu::BufferDescriptor descriptor{};
        descriptor.size = capacity;
        descriptor.usage =
            wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
        lightBuffer = device.CreateBuffer(&descriptor);
        lightBufferCapacity = capacity;
        buffersChanged = true;
    }

    if (textureBytes > textureBufferCapacity) {
        uint64_t capacity = textureBufferCapacity;
        while (capacity < textureBytes) {
            capacity *= 2;
        }

        wgpu::BufferDescriptor descriptor{};
        descriptor.size = capacity;
        descriptor.usage =
            wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
        textureBuffer = device.CreateBuffer(&descriptor);
        textureBufferCapacity = capacity;
        buffersChanged = true;
    }

    if (buffersChanged) {
        updateBindGroup();
    }
}

void Raytracer::draw(const Scene &scene, const Camera &camera) {
    if (!ready) {
        return;
    }

    std::vector<GpuRayTriangle> triangles;
    std::vector<GpuLightSample> lights;
    std::vector<uint32_t> texturePixels;

    for (const auto& model : scene.models) {
        const Material& material = model.material;
        uint32_t textureInfo[4]{};
        uint32_t normalMapInfo[4]{};
        const auto appendTexture = [&texturePixels](
            const TextureMap& texture,
            uint32_t info[4]
        ) {
            if (
                texture.name.empty() ||
                texture.width == 0 ||
                texture.height == 0 ||
                texture.pixels.empty()
            ) {
                return;
            }

            info[0] = static_cast<uint32_t>(texturePixels.size());
            info[1] = static_cast<uint32_t>(texture.width);
            info[2] = static_cast<uint32_t>(texture.height);
            info[3] = 1;
            texturePixels.insert(
                texturePixels.end(),
                texture.pixels.begin(),
                texture.pixels.end()
            );
        };
        appendTexture(material.texture, textureInfo);
        appendTexture(material.normalMap, normalMapInfo);

        for (const auto& triangle : model.triangles) {
            GpuRayTriangle gpu{};
            writeVec4(gpu.p0, triangle[0].position);
            writeVec4(gpu.p1, triangle[1].position);
            writeVec4(gpu.p2, triangle[2].position);
            writeVec4(gpu.n0, triangle[0].normal);
            writeVec4(gpu.n1, triangle[1].normal);
            writeVec4(gpu.n2, triangle[2].normal);
            writeVec4(gpu.faceNormal, triangle.normal);
            gpu.uv0[0] = triangle[0].texturePoint.x;
            gpu.uv0[1] = triangle[0].texturePoint.y;
            gpu.uv1[0] = triangle[1].texturePoint.x;
            gpu.uv1[1] = triangle[1].texturePoint.y;
            gpu.uv2[0] = triangle[2].texturePoint.x;
            gpu.uv2[1] = triangle[2].texturePoint.y;
            writeVec4(gpu.diffuse, material.diffuse);
            writeVec4(gpu.specular, material.specular);

            gpu.params[0] = material.ambient;
            gpu.params[1] = material.shininess;
            gpu.params[2] = model.sMode == FLAT ? 0.0f : 1.0f;
            gpu.params[3] = material.emissive ? 1.0f : 0.0f;
            gpu.optical[0] = material.reflectivity;
            gpu.optical[1] = material.transparency;
            gpu.optical[2] = material.metalness;
            gpu.optical[3] = material.refractiveIndex;
            std::copy(
                std::begin(textureInfo),
                std::end(textureInfo),
                std::begin(gpu.textureInfo)
            );
            std::copy(
                std::begin(normalMapInfo),
                std::end(normalMapInfo),
                std::begin(gpu.normalMapInfo)
            );
            triangles.push_back(gpu);
        }
    }

    for (const auto& light : scene.lights) {
        const size_t sampleCount = std::max<size_t>(1, light.samples.size());
        if (light.samples.empty()) {
            GpuLightSample gpu{};
            writeVec4(gpu.positionIntensity, light.position, light.intensity);
            writeVec4(gpu.colour, light.colour);
            lights.push_back(gpu);
            continue;
        }

        for (const auto& sample : light.samples) {
            GpuLightSample gpu{};
            writeVec4(
                gpu.positionIntensity,
                sample,
                light.intensity / static_cast<float>(sampleCount)
            );
            writeVec4(gpu.colour, light.colour);
            lights.push_back(gpu);
        }
    }

    const uint64_t triangleBytes = triangles.size() * sizeof(GpuRayTriangle);
    const uint64_t lightBytes = lights.size() * sizeof(GpuLightSample);
    const uint64_t textureBytes = texturePixels.size() * sizeof(uint32_t);
    ensureRayBuffers(triangleBytes, lightBytes, textureBytes);

    wgpu::Queue queue = device.GetQueue();
    if (!triangles.empty()) {
        queue.WriteBuffer(
            triangleBuffer,
            0,
            triangles.data(),
            triangleBytes
        );
    }
    if (!lights.empty()) {
        queue.WriteBuffer(lightBuffer, 0, lights.data(), lightBytes);
    }
    if (!texturePixels.empty()) {
        queue.WriteBuffer(textureBuffer, 0, texturePixels.data(), textureBytes);
    }

    GpuCameraData gpuCamera{};
    writeVec4(gpuCamera.origin, camera.position);

    const glm::mat3 inverseRotation = glm::inverse(camera.rotation);
    writeVec4(gpuCamera.right, glm::vec3(1, 0, 0) * inverseRotation);
    writeVec4(gpuCamera.up, glm::vec3(0, 1, 0) * inverseRotation);
    writeVec4(gpuCamera.forward, glm::vec3(0, 0, -1) * inverseRotation);

    const float canvasScale = static_cast<float>(height) / 2.0f;
    gpuCamera.viewport[0] = static_cast<float>(width);
    gpuCamera.viewport[1] = static_cast<float>(height);
    gpuCamera.viewport[2] = camera.focalLength * canvasScale;
    gpuCamera.viewport[3] = 20.0f;
    gpuCamera.counts[0] = static_cast<float>(triangles.size());
    gpuCamera.counts[1] = static_cast<float>(lights.size());
    writeVec4(gpuCamera.background, scene.backgroundColour(0, 0));

    queue.WriteBuffer(cameraBuffer, 0, &gpuCamera, sizeof(GpuCameraData));
    submit(pipeline, bindGroup);
}
