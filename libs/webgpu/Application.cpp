#include "Application.h"

namespace {

constexpr unsigned WIDTH = 2560;
constexpr unsigned HEIGHT = 1440;

}

Application::Application()
    : camera(WIDTH, HEIGHT, 3.0f, glm::vec3(0, 0, 4)),
      lights{Light(CEIL0, 15.0f, CEIL1 - CEIL0, CEIL2 - CEIL0)},
      scene(makeObjects(), lights) {
    setRenderMode(RenderMode::Wireframe);
}

Application::~Application() = default;

bool Application::run() {
    const EMSCRIPTEN_RESULT result = emscripten_set_keydown_callback(
        EMSCRIPTEN_EVENT_TARGET_WINDOW,
        this,
        EM_TRUE,
        handleKeydown
    );
    if (result != EMSCRIPTEN_RESULT_SUCCESS) {
        std::cerr << "Could not register keyboard controls." << std::endl;
        return false;
    }

    emscripten_set_main_loop_arg(mainLoop, this, 0, false);
    return true;
}

void Application::update() {
    if (renderer && renderer->isReady()) {
        renderer->draw(scene, camera);
    }

    camera.orbit();
}

void Application::setRenderMode(RenderMode mode) {
    if (renderMode == mode && renderer) {
        return;
    }

    renderer.reset();
    switch (mode) {
        case RenderMode::Wireframe:
            renderer = std::make_unique<Wireframer>(WIDTH, HEIGHT);
            break;
        case RenderMode::Rasterised:
            renderer = std::make_unique<Rasteriser>(WIDTH, HEIGHT);
            break;
        case RenderMode::Raytraced:
            renderer = std::make_unique<Raytracer>(WIDTH, HEIGHT);
            break;
    }

    renderMode = mode;
}

void Application::mainLoop(void *context) {
    static_cast<Application*>(context)->update();
}

EM_BOOL Application::handleKeydown(
    int,
    const EmscriptenKeyboardEvent *event,
    void *context
) {
    auto &application = *static_cast<Application*>(context);

    if (event->repeat && event->keyCode == 17) {
        return EM_TRUE;
    }

    switch (event->keyCode) {
        case 49: application.setRenderMode(RenderMode::Wireframe); break;
        case 50: application.setRenderMode(RenderMode::Rasterised); break;
        case 51: application.setRenderMode(RenderMode::Raytraced); break;
        case 87: application.camera.move(FORWARD); break;
        case 83: application.camera.move(BACKWARD); break;
        case 65: application.camera.move(LEFT); break;
        case 68: application.camera.move(RIGHT); break;
        case 81: application.camera.move(DOWN); break;
        case 69: application.camera.move(UP); break;
        case 37: application.camera.rotate(LEFT); break;
        case 38: application.camera.rotate(UP); break;
        case 39: application.camera.rotate(RIGHT); break;
        case 40: application.camera.rotate(DOWN); break;
        case 17: application.camera.toggleOrbit(); break;
        case 18: application.camera.reset(); break;
        case 32: application.camera.lookAt({0, 0, 0}); break;
        case 27: emscripten_cancel_main_loop(); break;
        default: return EM_FALSE;
    }

    return EM_TRUE;
}

std::vector<Obj> Application::makeObjects() {
    return {
        Obj{"./assets/sphere/glass-sphere.obj", PHONG, {-0.6, 0.3, -0.6}, 0.25f},
        Obj{"./assets/sphere/red-sphere.obj", PHONG, {-0.4, 0.5, -0.8}, 0.15f},
        Obj{"./assets/cornell-box/cornell-box.obj", FLAT},
        Obj{"./assets/sphere/gold-sphere.obj", PHONG},
        Obj{"./assets/bunny/glass-bunny.obj", PHONG},
        Obj{"./assets/hackspace-logo/logo.obj", FLAT, {0.1f, 0.1f, -0.93f}, 0.0015f}
    };
}
