#pragma once

#include "Camera.h"
#include "Light.h"
#include "Obj.h"
#include "Scene.h"
#include "Rasteriser.h"
#include "Raytracer.h"
#include "Renderer.h"
#include "Wireframer.h"

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include <memory>
#include <vector>
#include <iostream>

class Renderer;

class Application {
public:
    Application();
    ~Application();

    bool run();

private:
    enum class RenderMode {
        Wireframe,
        Rasterised,
        Raytraced
    };

    Camera camera;
    std::vector<Light> lights;
    Scene scene;
    std::unique_ptr<Renderer> renderer;
    RenderMode renderMode = RenderMode::Raytraced;

    void update();
    void setRenderMode(RenderMode mode);

    static void mainLoop(void *context);
    static EM_BOOL handleKeydown(
        int eventType,
        const EmscriptenKeyboardEvent *event,
        void *context
    );
    static std::vector<Obj> makeObjects();
};
