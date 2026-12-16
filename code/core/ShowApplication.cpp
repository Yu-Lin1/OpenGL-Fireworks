#include "Application.h"
#include "Fireworks.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

namespace fw {
namespace {
struct Window {
    GLFWwindow* handle = nullptr;
    ~Window() { glfwTerminate(); }

    void open(bool hidden) {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_VISIBLE, !hidden);
        handle = glfwCreateWindow(scene::width, scene::height, "OpenGL Fireworks", nullptr, nullptr);
        if (!handle) throw std::runtime_error("OpenGL 3.3 Core context unavailable");
        glfwMakeContextCurrent(handle);
        if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_3_3) {
            throw std::runtime_error("GLAD initialization failed");
        }
        glfwSwapInterval(hidden ? 0 : 1);
    }

    void toggleFullscreen() {
        if (glfwGetWindowMonitor(handle)) {
            glfwSetWindowMonitor(handle, nullptr, x_, y_, width_, height_, 0);
            return;
        }
        auto* monitor = glfwGetPrimaryMonitor();
        const auto* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
        if (!mode) return;
        glfwGetWindowPos(handle, &x_, &y_);
        glfwGetWindowSize(handle, &width_, &height_);
        glfwSetWindowMonitor(handle, monitor, 0, 0, mode->width, mode->height, mode->refreshRate);
    }

private:
    int x_ = 0, y_ = 0, width_ = scene::width, height_ = scene::height;
};

const char* showPath(Show show) {
    switch (show) {
        case Show::Classic: return "assets/shows/classic.json";
        case Show::Romantic: return "assets/shows/romantic.json";
        case Show::Finale: return "assets/shows/finale.json";
    }
    throw std::invalid_argument("Unknown firework show");
}

class ShowSession {
public:
    Controls controls;
    Camera camera;
    Timer clock;
    ParticleSystem particles;
    Scene scenery;
    Water water;
    PostProcessing post;
    Audio audio;

    ShowSession() {
        resetCamera();
        controls.render.bloomStrength = .78f;
        show_.load(showPath(controls.show));
    }

    void resetCamera() {
        camera.reset();
        camera.settings.fixedEye = {0.f, 9.f, 115.f};
        camera.settings.fixedTarget = {0.f, 5.f, 0.f};
        camera.update(.7f);
        controls.camera = camera.mode();
    }

    void update(const Commands& cmd, double elapsed) {
        if (loadedShow_ != controls.show) {
            show_.load(showPath(controls.show));
            loadedShow_ = controls.show;
        }
        if (controls.automatic && !wasAutomatic_) show_.reset();
        wasAutomatic_ = controls.automatic;
        if (cmd.reset) {
            clock.reset();
            particles.reset();
            scenery.reset();
            water.resetImpacts();
            show_.reset();
            audio.reset();
        }

        clock.setPaused(controls.paused);
        audio.configure(controls.audio, controls.paused);
        const float dt = static_cast<float>(Timer::step);
        const int steps = cmd.reset ? 0 : clock.advance(elapsed);
        const double start = clock.time() - steps * Timer::step;
        if (!controls.paused && !cmd.reset && cmd.launch) launch(controls.firework, start);
        for (int i = 0; i < steps; ++i) {
            const double time = start + (i + 1) * Timer::step;
            if (controls.automatic) {
                for (const auto& cue : show_.update(dt)) launch(cue, time);
            }
            auto events = particles.update(dt, time, controls.render);
            scenery.update(dt, events, controls.render.dynamicLighting);
            water.addImpacts(particles.waterImpacts(), static_cast<float>(time));
            for (const auto& event : events) audio.onExplosion(event);
        }
        if (!controls.render.dynamicLighting) scenery.reset();

        camera.setMode(controls.camera);
        const auto mode = camera.mode();
        const float cameraDt = mode == CameraMode::Orbit || mode == CameraMode::Cinematic
            ? steps * dt : static_cast<float>(std::min(elapsed, 0.1));
        camera.update(cameraDt);
    }

    unsigned int draw(int width, int height) {
        glViewport(0, 0, width, height);
        post.resize(width, height);
        const auto view = camera.view(static_cast<float>(width) / height);
        ReflectionMap reflection{};
        if (controls.render.reflection) {
            const auto mirrored = mirrorView(view, scene::lake);
            post.beginReflection();
            scenery.drawSkyAndGround(mirrored);
            particles.draw(mirrored);
            reflection = post.endReflection(mirrored);
        }
        post.beginHDR();
        scenery.drawSkyAndGround(view);
        water.draw(view, scenery.lights(), reflection, static_cast<float>(clock.time()), controls.render);
        particles.draw(view);
        post.present(controls.render);
        return reflection.texture;
    }

private:
    FireworkShow show_;
    Show loadedShow_ = Show::Classic;
    bool wasAutomatic_ = false;

    void launch(const FireworkConfig& config, double time) {
        audio.onLaunch(particles.launch(config, time));
    }
};

void updateCameraInput(GLFWwindow* w, ShowSession& show, const GUI& ui,
                       float dt, double& previousX, double& previousY) {
    double x, y;
    glfwGetCursorPos(w, &x, &y);
    if (!ui.capturesMouse() && glfwGetMouseButton(w, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) {
        show.camera.rotate(static_cast<float>(x - previousX) * .004f,
                           static_cast<float>(previousY - y) * .004f);
    }
    previousX = x;
    previousY = y;
    if (ui.capturesKeyboard()) return;

    auto& mode = show.controls.camera;
    if (ImGui::IsKeyPressed(ImGuiKey_1, false)) mode = CameraMode::Free;
    if (ImGui::IsKeyPressed(ImGuiKey_2, false)) mode = CameraMode::Fixed;
    if (ImGui::IsKeyPressed(ImGuiKey_3, false)) mode = CameraMode::Orbit;
    if (ImGui::IsKeyPressed(ImGuiKey_4, false)) mode = CameraMode::Cinematic;
    if (ImGui::IsKeyPressed(ImGuiKey_R, false)) {
        show.resetCamera();
    }

    show.camera.setMode(mode);
    auto down = [w](int key) { return glfwGetKey(w, key) == GLFW_PRESS; };
    const glm::vec3 move(down(GLFW_KEY_D) - down(GLFW_KEY_A),
                        down(GLFW_KEY_E) - down(GLFW_KEY_Q),
                        down(GLFW_KEY_W) - down(GLFW_KEY_S));
    if (glm::dot(move, move) > 0.f) {
        const float boost = down(GLFW_KEY_LEFT_SHIFT) || down(GLFW_KEY_RIGHT_SHIFT) ? 3.f : 1.f;
        show.camera.move(glm::normalize(move) * dt * show.camera.settings.speed * boost);
    }
}

void requireSmoke(bool passed, const char* message) {
    if (!passed) throw std::runtime_error(message);
}

void simulateSmoke(ShowSession& show) {
    show.controls.audio.volume = 0.f;
    Commands cmd{};
    cmd.launch = true;
    show.update(cmd, Timer::step);
    requireSmoke(show.particles.particleCount() == 1 && show.audio.acceptedCount() == 1,
                 "Manual launch did not reach the particle and audio systems");
    show.controls.paused = true;
    const auto time = show.clock.time();
    show.update(cmd, Timer::step);
    requireSmoke(show.clock.time() == time && show.audio.acceptedCount() == 1,
                 "Pause did not stop firing and the simulation clock");
    show.controls.paused = false;
    cmd = {};
    cmd.reset = true;
    show.update(cmd, 0.);
    requireSmoke(show.particles.particleCount() == 0 && show.audio.acceptedCount() == 0,
                 "Reset did not clear the show");

    show.controls.automatic = true;
    show.update({}, Timer::step);
    requireSmoke(show.audio.acceptedCount() == 1, "Classic show did not launch");
    show.controls.show = Show::Finale;
    show.update({}, Timer::step);
    requireSmoke(show.audio.acceptedCount() == 4, "Finale selection did not start its three launches");
    for (int i = 0; i < 960 && show.scenery.lights().empty(); ++i) {
        show.update({}, Timer::step);
    }
    requireSmoke(!show.scenery.lights().empty() && show.audio.acceptedCount() > 4,
                 "Explosions did not reach the lighting and audio systems");
    for (int i = 0; i < 54; ++i) show.update({}, Timer::step);

    ParticleSystem lowBurst;
    FireworkConfig config;
    config.height = 15.f;
    config.speed = 32.f;
    lowBurst.launch(config, 0.);
    for (int i = 1; i <= 720; ++i) {
        lowBurst.update(static_cast<float>(Timer::step), i * Timer::step, show.controls.render);
        if (!lowBurst.waterImpacts().empty()) {
            const auto& hit = lowBurst.waterImpacts().front();
            requireSmoke(std::abs(hit.position.y - scene::lake) < .001f,
                         "Water impact was not on the lake plane");
            return;
        }
    }
    throw std::runtime_error("Low-altitude firework produced no water impacts");
}

std::vector<unsigned char> readFramebuffer(int width, int height) {
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
}

void captureSmoke(int width, int height) {
    const auto pixels = readFramebuffer(width, height);
    std::ofstream file("preview.ppm", std::ios::binary);
    file << "P6\n" << width << ' ' << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            file.write(reinterpret_cast<const char*>(&pixels[4 * (y * width + x)]), 3);
        }
    }
    requireSmoke(static_cast<bool>(file), "Could not save preview.ppm");
}
}

int Application::run(bool smoke) {
    Window window;
    window.open(smoke);
    auto* w = window.handle;
    ShowSession show;
    glfwSetWindowUserPointer(w, &show.camera);
    glfwSetScrollCallback(w, [](GLFWwindow* current, double, double delta) {
        if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse) return;
        static_cast<Camera*>(glfwGetWindowUserPointer(current))->zoom(static_cast<float>(delta));
    });
    GUI ui;
    ui.initialize(w);
    double previousX, previousY;
    glfwGetCursorPos(w, &previousX, &previousY);
    if (smoke) {
        simulateSmoke(show);
        auto drawPanel = [&] {
            ui.beginFrame(show.controls, show.particles.particleCount());
            ui.draw();
            return ImGui::GetDrawData()->TotalVtxCount;
        };
        drawPanel(); // ImGui lays out a new window on its first frame.
        requireSmoke(drawPanel() > 0, "Console did not initially render");
        ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, true);
        requireSmoke(drawPanel() == 0 && !ui.capturesMouse() && !ui.capturesKeyboard(),
                     "F1 did not hide the console and release input");
        const auto timeBefore = show.clock.time();
        const auto acceptedBefore = show.audio.acceptedCount();
        Commands fire{};
        fire.launch = true;
        show.update(fire, Timer::step);
        requireSmoke(show.clock.time() > timeBefore && show.controls.automatic,
                     "The show stopped while the console was hidden");
        requireSmoke(show.audio.acceptedCount() > acceptedBefore,
                     "Manual launch was ignored while the console was hidden");
        ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, false);
        requireSmoke(drawPanel() == 0, "Releasing F1 changed console visibility");
        ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, true);
        requireSmoke(drawPanel() > 0, "F1 did not restore the console");
        ImGui::GetIO().AddKeyEvent(ImGuiKey_F1, false);
    }
    const bool resizeSmoke = smoke && std::getenv("FW_WIDE");
    bool resized = false;
    show.clock.tick();
    while (!glfwWindowShouldClose(w)) {
        glfwPollEvents();
        int width, height;
        glfwGetFramebufferSize(w, &width, &height);
        if (width <= 0 || height <= 0) {
            glfwWaitEventsTimeout(.1);
            show.clock.tick();
            continue;
        }
        const float elapsed = show.clock.tick();
        const Commands cmd = ui.beginFrame(show.controls, show.particles.particleCount());
        if (cmd.quit) break;
        updateCameraInput(w, show, ui, std::min(elapsed, .1f), previousX, previousY);
        if (!smoke) show.update(cmd, elapsed);
        const auto reflection = show.draw(width, height);
        if (smoke) {
            requireSmoke(reflection != 0, "Reflection pass did not produce a texture");
            const auto pixels = readFramebuffer(width, height);
            std::size_t brightPixels = 0;
            for (std::size_t i = 0; i < pixels.size(); i += 4) {
                if (std::max({pixels[i], pixels[i+1], pixels[i+2]}) > 180) ++brightPixels;
            }
            requireSmoke(brightPixels > 50, "Integrated show rendered no visible highlights");
        }
        ui.draw();
        if (smoke) {
            if (resizeSmoke && !resized) {
                resized = true;
                glfwSwapBuffers(w);
                glfwSetWindowSize(w, 2560, 1600);
                continue;
            }
            if (std::getenv("FW_CAPTURE")) captureSmoke(width, height);
            requireSmoke(glGetError() == GL_NO_ERROR, "OpenGL error in integrated show");
            return 0;
        }
        glfwSwapBuffers(w);
        if (cmd.toggleFullscreen) window.toggleFullscreen();
    }
    return 0;
}
} // namespace fw
