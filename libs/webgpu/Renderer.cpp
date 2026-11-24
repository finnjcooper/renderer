#include "Renderer.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>
#include <utility>

Renderer::Renderer(unsigned width, unsigned height)
    : width(width), height(height) {}

bool Renderer::isReady() const {
    return ready;
}

bool Renderer::initialise() {
    wgpu::InstanceFeatureName timedWaitAny =
        wgpu::InstanceFeatureName::TimedWaitAny;
    wgpu::InstanceDescriptor descriptor{};
    descriptor.requiredFeatureCount = 1;
    descriptor.requiredFeatures = &timedWaitAny;

    instance = wgpu::CreateInstance(&descriptor);
    if (!createDevice() || !configureSurface()) {
        std::cerr << "WebGPU initialisation failed." << std::endl;
        return false;
    }

    return true;
}

bool Renderer::createDevice() {
    wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvasDescriptor{};
    canvasDescriptor.selector = "#canvas";

    wgpu::SurfaceDescriptor surfaceDescriptor{};
    surfaceDescriptor.nextInChain = &canvasDescriptor;
    surface = instance.CreateSurface(&surfaceDescriptor);

    wgpu::RequestAdapterOptions adapterOptions{};
    adapterOptions.compatibleSurface = surface;
    adapterReady = false;
    const wgpu::Future adapterFuture = instance.RequestAdapter(
        &adapterOptions,
        wgpu::CallbackMode::WaitAnyOnly,
        [this](
            wgpu::RequestAdapterStatus status,
            wgpu::Adapter requestedAdapter,
            wgpu::StringView
        ) {
            if (status == wgpu::RequestAdapterStatus::Success) {
                adapter = std::move(requestedAdapter);
                adapterReady = true;
            }
        }
    );

    instance.WaitAny(adapterFuture, std::numeric_limits<uint64_t>::max());
    if (!adapterReady) {
        std::cerr << "Could not acquire WebGPU adapter." << std::endl;
        return false;
    }

    wgpu::DeviceDescriptor deviceDescriptor{};
    deviceReady = false;
    const wgpu::Future deviceFuture = adapter.RequestDevice(
        &deviceDescriptor,
        wgpu::CallbackMode::WaitAnyOnly,
        [this](
            wgpu::RequestDeviceStatus status,
            wgpu::Device requestedDevice,
            wgpu::StringView
        ) {
            if (status == wgpu::RequestDeviceStatus::Success) {
                device = std::move(requestedDevice);
                deviceReady = true;
            }
        }
    );

    instance.WaitAny(deviceFuture, std::numeric_limits<uint64_t>::max());
    if (!deviceReady) {
        std::cerr << "Could not acquire WebGPU device." << std::endl;
        return false;
    }

    std::cout << "WebGPU device initialised." << std::endl;
    return true;
}

bool Renderer::configureSurface() {
    wgpu::SurfaceCapabilities capabilities{};
    surface.GetCapabilities(adapter, &capabilities);
    if (capabilities.formatCount == 0) {
        std::cerr << "No supported WebGPU surface formats." << std::endl;
        return false;
    }

    surfaceFormat = capabilities.formats[0];
    wgpu::SurfaceConfiguration config{};
    config.device = device;
    config.format = surfaceFormat;
    config.usage = wgpu::TextureUsage::RenderAttachment;
    config.width = static_cast<uint32_t>(width);
    config.height = static_cast<uint32_t>(height);
    config.presentMode = wgpu::PresentMode::Fifo;
    config.alphaMode = wgpu::CompositeAlphaMode::Auto;
    surface.Configure(&config);

    return true;
}

bool Renderer::loadShader(
    const char *path,
    wgpu::ShaderModule &shaderModule
) {
    std::ifstream file(path);
    if (!file) {
        std::cerr << "Could not read WebGPU shader: " << path << std::endl;
        return false;
    }

    std::string source;
    source.assign(
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    );
    wgpu::ShaderSourceWGSL shaderSource{};
    shaderSource.code = source.c_str();
    wgpu::ShaderModuleDescriptor descriptor{};
    descriptor.nextInChain = &shaderSource;
    shaderModule = device.CreateShaderModule(&descriptor);
    return true;
}

void Renderer::ensureVertexBuffer(uint64_t requiredBytes) {
    if (requiredBytes <= vertexBufferCapacity) {
        return;
    }

    uint64_t capacity = 256;
    while (capacity < requiredBytes) {
        capacity *= 2;
    }

    wgpu::BufferDescriptor descriptor{};
    descriptor.size = capacity;
    descriptor.usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst;
    vertexBuffer = device.CreateBuffer(&descriptor);
    vertexBufferCapacity = capacity;
}

void Renderer::submit(
    const std::vector<GPUVertex> &vertices,
    const wgpu::RenderPipeline &pipeline,
    const wgpu::TextureView *depthTextureView
) {
    const uint64_t vertexCount = vertices.size();
    const uint64_t requiredBytes = vertexCount * sizeof(GPUVertex);
    if (vertexCount > 0) {
        ensureVertexBuffer(requiredBytes);
        wgpu::Queue queue = device.GetQueue();
        queue.WriteBuffer(vertexBuffer, 0, vertices.data(), requiredBytes);
    }

    submitFrame(
        pipeline,
        static_cast<uint32_t>(vertexCount),
        nullptr,
        depthTextureView
    );
}

void Renderer::submit(
    const wgpu::RenderPipeline& pipeline,
    const wgpu::BindGroup& bindGroup
) {
    submitFrame(pipeline, 3, &bindGroup, nullptr);
}

void Renderer::submitFrame(
    const wgpu::RenderPipeline& pipeline,
    uint32_t vertexCount,
    const wgpu::BindGroup* bindGroup,
    const wgpu::TextureView* depthTextureView
) {
    wgpu::SurfaceTexture surfaceTexture{};
    surface.GetCurrentTexture(&surfaceTexture);
    if (
        surfaceTexture.status !=
            wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal &&
        surfaceTexture.status !=
            wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal
    ) {
        std::cerr << "Could not acquire WebGPU surface texture." << std::endl;
        return;
    }

    wgpu::TextureView textureView = surfaceTexture.texture.CreateView();
    wgpu::RenderPassColorAttachment colourAttachment{};
    colourAttachment.view = textureView;
    colourAttachment.loadOp = wgpu::LoadOp::Clear;
    colourAttachment.storeOp = wgpu::StoreOp::Store;
    colourAttachment.clearValue.r = 0.05;
    colourAttachment.clearValue.g = 0.05;
    colourAttachment.clearValue.b = 0.07;
    colourAttachment.clearValue.a = 1.0;

    wgpu::RenderPassDescriptor descriptor{};
    descriptor.colorAttachmentCount = 1;
    descriptor.colorAttachments = &colourAttachment;

    wgpu::RenderPassDepthStencilAttachment depthAttachment{};
    if (depthTextureView != nullptr) {
        depthAttachment.view = *depthTextureView;
        depthAttachment.depthLoadOp = wgpu::LoadOp::Clear;
        depthAttachment.depthStoreOp = wgpu::StoreOp::Store;
        depthAttachment.depthClearValue = 1.0f;
        depthAttachment.depthReadOnly = false;
        descriptor.depthStencilAttachment = &depthAttachment;
    }

    wgpu::CommandEncoder encoder = device.CreateCommandEncoder();
    wgpu::RenderPassEncoder renderPass = encoder.BeginRenderPass(&descriptor);
    renderPass.SetPipeline(pipeline);
    if (bindGroup != nullptr) {
        renderPass.SetBindGroup(0, *bindGroup);
    }
    if (vertexCount > 0) {
        if (bindGroup == nullptr) {
            renderPass.SetVertexBuffer(0, vertexBuffer, 0, static_cast<uint64_t>(vertexCount) * sizeof(GPUVertex));
        }
        renderPass.Draw(vertexCount, 1, 0, 0);
    }
    renderPass.End();

    wgpu::CommandBuffer commands = encoder.Finish();
    wgpu::Queue queue = device.GetQueue();
    queue.Submit(1, &commands);
}
