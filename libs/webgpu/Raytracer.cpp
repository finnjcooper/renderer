#include "Raytracer.h"

bool Raytracer::createPipeline() {
    if (!loadShader("/shaders/raytrace.wgsl", shaderModule)) {
        return false;
    }

    wgpu::BindGroupLayoutEntry layoutEntries[3]{};
    layoutEntries[0].binding = 0;
    layoutEntries[0].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[0].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    layoutEntries[1].binding = 1;
    layoutEntries[1].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[1].buffer.type = wgpu::BufferBindingType::ReadOnlyStorage;
    layoutEntries[2].binding = 2;
    layoutEntries[2].visibility = wgpu::ShaderStage::Fragment;
    layoutEntries[2].buffer.type = wgpu::BufferBindingType::Uniform;

    wgpu::BindGroupLayoutDescriptor bindGroupLayoutDescriptor{};
    bindGroupLayoutDescriptor.entryCount = 3;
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
    wgpu::BindGroupEntry entries[3]{};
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

    wgpu::BindGroupDescriptor descriptor{};
    descriptor.layout = bindGroupLayout;
    descriptor.entryCount = 3;
    descriptor.entries = entries;
    bindGroup = device.CreateBindGroup(&descriptor);
}

void Raytracer::ensureRayBuffers(uint64_t triangleBytes, uint64_t lightBytes) {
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

    for (const auto& model : scene.models) {
        const Material& material = model.material;

        for (const auto& triangle : model.triangles) {
            GpuRayTriangle gpu{};
            writeVec4(gpu.p0, triangle[0].position);
            writeVec4(gpu.p1, triangle[1].position);
            writeVec4(gpu.p2, triangle[2].position);
            writeVec4(gpu.n0, triangle[0].normal);
            writeVec4(gpu.n1, triangle[1].normal);
            writeVec4(gpu.n2, triangle[2].normal);
            writeVec4(gpu.faceNormal, triangle.normal);
            writeVec4(gpu.diffuse, material.diffuse);
            writeVec4(gpu.specular, material.specular);

            gpu.params[0] = material.ambient;
            gpu.params[1] = material.shininess;
            gpu.params[2] = model.sMode == FLAT ? 0.0f : 1.0f;
            gpu.params[3] = material.emissive ? 1.0f : 0.0f;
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
    ensureRayBuffers(triangleBytes, lightBytes);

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
