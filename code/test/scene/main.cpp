#include "scene/Lighting.h"
#include "scene/Scene.h"
#include "scene/Water.h"
#include "core/Shader.h"
#include "rendering/Reflection.h"
#include "rendering/PostProcessing.h"
#include "particle/ParticleSystem.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
using namespace fw;
constexpr int width = 1600, height = 900;

ExplosionEvent event(glm::vec3 position, glm::vec3 color, float strength) {
    ExplosionEvent result;
    result.position = position;
    result.color = color;
    result.intensity = strength;
    result.radius = 27.f;
    return result;
}

int testLights() {
    Scene scene;
    const auto source = event({1,2,3}, {.9f,.3f,.1f}, 8.f);
    const auto light = lightFrom(source);
    if (light.position != source.position || light.color != source.color ||
        light.intensity != 8.f || light.radius != source.radius) return 1;

    scene.update(0.f, {source, source}, true);
    scene.update(.5f, {}, true);
    if (scene.lights().size() != 2 || scene.lights().front().age != .5f) return 2;
    scene.update(1.1f, {}, true);
    if (!scene.lights().empty()) return 3;
    scene.update(0.f, Explosions(maxSceneLights + 2, source), true);
    if (scene.lights().size() != maxSceneLights) return 4;
    scene.update(0.f, {source}, false);
    if (!scene.lights().empty()) return 5;
    scene.update(0.f, {source}, true);
    scene.reset();
    if (!scene.lights().empty()) return 6;

    auto secondary = event({4,5,6}, source.color, 4.2f);
    secondary.secondary = true;
    auto contains = [&](const ExplosionEvent& burst) {
        return std::any_of(scene.lights().begin(), scene.lights().end(),
            [&](const PointLight& light) { return light.position == burst.position; });
    };
    scene.update(0.f, {source}, true);
    scene.update(.2f, Explosions(maxSceneLights, secondary), true);
    if (scene.lights().size() != maxSceneLights || !contains(source)) return 7;

    // A weaker newcomer must not evict an active light, even on a tie.
    auto incoming = event({7,8,9}, source.color, secondary.intensity);
    scene.update(0.f, {incoming}, true);
    if (contains(incoming)) return 8;
    incoming.intensity = 1.f;
    scene.update(0.f, {incoming}, true);
    if (contains(incoming)) return 9;

    // At 0.4 s the secondary lights have faded below 1, the primary is still above 1.
    scene.update(.4f, {incoming}, true);
    if (!contains(incoming) || !contains(source) || scene.lights().size() != maxSceneLights) return 10;

    // The primary can also be replaced once its actual power drops below 4.2.
    scene.update(.6f, Explosions(maxSceneLights, secondary), true);
    if (contains(source) || contains(incoming) || scene.lights().size() != maxSceneLights) return 11;
    return 0;
}

struct Window {
    GLFWwindow* handle = nullptr;
    explicit Window(bool visible) {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_SRGB_CAPABLE,GLFW_TRUE);
        glfwWindowHint(GLFW_RESIZABLE,GLFW_FALSE);
        glfwWindowHint(GLFW_VISIBLE,visible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_SAMPLES,4);
        handle = glfwCreateWindow(visible ? 1280 : width, visible ? 720 : height,
                                  "Fireworks | Scene and Lighting Preview",nullptr,nullptr);
        if (handle) {
            glfwMakeContextCurrent(handle);
            if (gladLoadGL(glfwGetProcAddress)) return;
            glfwDestroyWindow(handle);
        }
        glfwTerminate();
        throw std::runtime_error("OpenGL 3.3 context creation failed");
    }
    ~Window() {
        glfwDestroyWindow(handle);
        glfwTerminate();
    }
};

struct TestReflection {
    GLuint fbo = 0, texture = 0, depth = 0;

    void initialize() {
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D,texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture,0);
        glGenRenderbuffers(1,&depth);
        glBindRenderbuffer(GL_RENDERBUFFER,depth);
        glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,width,height);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depth);
        const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        if (status != GL_FRAMEBUFFER_COMPLETE) throw std::runtime_error("Test reflection FBO incomplete");
    }

    ~TestReflection() {
        glDeleteRenderbuffers(1,&depth);
        glDeleteTextures(1,&texture);
        glDeleteFramebuffers(1,&fbo);
    }
};

// Static luminous strokes make it possible to inspect reflections before particle integration.
class TestBursts {
public:
    explicit TestBursts(const Explosions& events) {
        std::mt19937 rng(47);
        std::uniform_real_distribution<float> unit(0.f,1.f);
        std::vector<Spark> vertices;
        for (std::size_t burst = 0; burst < events.size(); ++burst) {
            const auto& source = events[burst];
            for (int i=0; i<112; ++i) {
                const float angle = 6.2831853f*unit(rng);
                const float y = 2.f*unit(rng)-1.f;
                const float r = std::sqrt(1.f-y*y);
                glm::vec3 direction{r*std::cos(angle),y,r*std::sin(angle)};
                if (burst == 1) direction.y *= .57f;
                const float length = (burst == 1 ? 15.f : 12.f) * (.5f+.5f*unit(rng));
                const auto color = glm::mix(source.color, glm::vec3(1.f), .40f*unit(rng));
                auto position = [&](float t) {
                    return source.position + direction*(length*t) - glm::vec3(0,2.6f*t*t,0);
                };
                const float start = .24f+.44f*unit(rng);
                const float tip = .78f+.22f*unit(rng);
                const float middle = glm::mix(start,tip,.70f);
                vertices.push_back({position(start),color*.006f});
                vertices.push_back({position(middle),color*.28f});
                vertices.push_back({position(middle),color*.28f});
                vertices.push_back({position(tip),color*1.65f});
            }
        }
        shader_.load("shaders/scene/preview.vert","shaders/scene/preview.frag");
        count_ = static_cast<GLsizei>(vertices.size());
        glGenVertexArrays(1,&vao_);
        glGenBuffers(1,&buffer_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER,buffer_);
        glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Spark),vertices.data(),GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Spark),nullptr);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Spark),
                              reinterpret_cast<const void*>(offsetof(Spark,color)));
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glBindVertexArray(0);
    }

    ~TestBursts() {
        glDeleteBuffers(1,&buffer_);
        glDeleteVertexArrays(1,&vao_);
    }

    void draw(const View& view) const {
        shader_.bind();
        shader_.set("viewProjection",view.projection*view.view);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE);
        glDepthMask(GL_FALSE);
        glBindVertexArray(vao_);
        glDrawArrays(GL_LINES,0,count_);
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

private:
    struct Spark { glm::vec3 position, color; };
    Shader shader_;
    GLuint vao_ = 0, buffer_ = 0;
    GLsizei count_ = 0;
};

void saveBmp(const std::filesystem::path& path, int w, int h) {
    const std::uint32_t stride = (3*w+3) & ~3;
    const std::uint32_t size = stride*h;
    std::vector<char> pixels(size);
    glPixelStorei(GL_PACK_ALIGNMENT,4);
    glReadPixels(0,0,w,h,GL_BGR,GL_UNSIGNED_BYTE,pixels.data());
    std::ofstream file(path,std::ios::binary);
    auto number = [&](std::uint32_t value,int bytes) {
        for (int i=0; i<bytes; ++i) file.put(static_cast<char>((value >> (8*i)) & 255));
    };
    file.write("BM",2);
    number(54+size,4); number(0,4); number(54,4);
    number(40,4); number(w,4); number(h,4);
    number(1,2); number(24,2); number(0,4); number(size,4);
    for (int i=0; i<4; ++i) number(0,4);
    file.write(pixels.data(),pixels.size());
    if (!file) throw std::runtime_error("Screenshot write failed");
}

void integratedPreview(bool visible, const std::filesystem::path& output) {
    Window window(visible);
    int w, h;
    glfwGetFramebufferSize(window.handle,&w,&h);
    glViewport(0,0,w,h);
    Scene scene;
    Water water;
    ParticleSystem particles;
    PostProcessing post;
    post.resize(w,h);
    RenderSettings settings;
    settings.bloomStrength = .75f;
    const std::array<FireworkConfig,3> shells{{
        {FireworkType::Sphere, {-34,0,-8}, {1,.23f,.035f}, 350,22,31,false},
        {FireworkType::Ring, {0,0,-39}, {.03f,.55f,1}, 245,28,42,false},
        {FireworkType::Sphere, {34,0,-12}, {1,.045f,.33f}, 370,23,33,false}
    }};
    constexpr double step = 1.0/60.0;
    int tick = 0;
    int bursts = 0;
    auto advance = [&] {
        if (tick == 0) particles.launch(shells[1],0);
        if (tick == 20) particles.launch(shells[0],tick*step);
        if (tick == 16) particles.launch(shells[2],tick*step);
        ++tick;
        const auto events = particles.update(float(step),tick*step,settings);
        scene.update(float(step),events,settings.dynamicLighting);
        bursts += static_cast<int>(events.size());
    };
    auto render = [&](bool side, RenderSettings options) {
        const glm::vec3 eye = side ? glm::vec3(32,9,86) : glm::vec3(0,9,106);
        const View view{glm::lookAt(eye,glm::vec3(0,7,-24),glm::vec3(0,1,0)),
                        glm::perspective(glm::radians(54.f),float(w)/h,.1f,1000.f),eye};
        ReflectionMap reflection;
        if (options.reflection) {
            const auto mirror = mirrorView(view,fw::scene::lake);
            post.beginReflection();
            scene.drawSkyAndGround(mirror);
            // Particle shader does not write gl_ClipDistance. Clip terrain only.
            glDisable(GL_CLIP_DISTANCE0);
            particles.draw(mirror);
            reflection = post.endReflection(mirror);
            if (!glIsTexture(reflection.texture)) throw std::runtime_error("Missing reflection texture");
        }
        post.beginHDR();
        scene.drawSkyAndGround(view);
        water.draw(view,scene.lights(),reflection,float(tick*step),options);
        particles.draw(view);
        post.present(options);
        if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("Integrated draw failed");
    };

    if (!visible) {
        std::filesystem::create_directories(output);
        auto capture = [&](const char* name, bool side, RenderSettings options) {
            render(side,options);
            saveBmp(output/name,w,h);
            std::cout << name << " tick=" << tick << " bursts=" << bursts
                      << " lights=" << scene.lights().size()
                      << " particles=" << particles.particleCount() << '\n';
        };
        while (tick < 85) advance();
        capture("launch.bmp",false,settings);
        while (bursts < 3 && tick < 300) advance();
        if (bursts != 3 || scene.lights().size()!=3)
            throw std::runtime_error("Expected three simultaneous explosion lights");
        for (int i=0; i<40; ++i) advance();
        capture("lake.bmp",false,settings);
        auto off = settings;
        off.reflection = false;
        off.bloom = false;
        capture("off.bmp",false,off);
        for (int i=0; i<19; ++i) advance();
        capture("shore.bmp",true,settings);
        while (tick < 390) advance();
        if (!scene.lights().empty()) throw std::runtime_error("Expired lights remain");
        return;
    }

    glfwSwapInterval(1);
    double last = glfwGetTime();
    double elapsed = 0;
    while (!glfwWindowShouldClose(window.handle)) {
        glfwPollEvents();
        if (glfwGetKey(window.handle,GLFW_KEY_ESCAPE)==GLFW_PRESS) break;
        const double now = glfwGetTime();
        elapsed += std::min(.1,now-last);
        last = now;
        while (elapsed >= step) {
            if (tick >= 390) {
                particles.reset();
                scene.reset();
                bursts = tick = 0;
            }
            advance();
            elapsed -= step;
        }
        auto options = settings;
        if (glfwGetKey(window.handle,GLFW_KEY_3)==GLFW_PRESS)
            options.reflection = options.bloom = false;
        render(glfwGetKey(window.handle,GLFW_KEY_2)==GLFW_PRESS,options);
        glfwSwapBuffers(window.handle);
    }
}

void preview(bool visible, const std::filesystem::path& output) {
    Window window(visible);
    Scene scene;
    Water water;
    TestReflection reflection;
    reflection.initialize();
    const Explosions events{
        event({-36,33,-22},{1,.22f,.045f},9.f),
        event({.0f,44,-48},{.12f,.60f,1},10.f),
        event({34,27,-13},{1,.08f,.43f},8.f)
    };
    TestBursts bursts(events);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0,0,0,1);
    auto frame = [&](int mode, float time) {
        int w,h;
        glfwGetFramebufferSize(window.handle,&w,&h);
        if (w <= 0 || h <= 0) return;
        const glm::vec3 eye = mode == 1 ? glm::vec3(29,8,75) : glm::vec3(0,10,103);
        const glm::vec3 target = mode == 1 ? glm::vec3(-3,-3,-31) : glm::vec3(0,5,-23);
        const View view{glm::lookAt(eye,target,glm::vec3(0,1,0)),
            glm::perspective(glm::radians(51.f),float(w)/h,.1f,1000.f),eye};
        RenderSettings settings;
        settings.dynamicLighting = mode != 2;
        settings.reflection = mode != 2;
        settings.ripples = mode != 2;
        scene.reset();
        scene.update(0.f,events,settings.dynamicLighting);
        scene.update(.17f+.06f*std::sin(time),{},settings.dynamicLighting);
        ReflectionMap map;
        if (settings.reflection) {
            const View mirror = mirrorView(view,fw::scene::lake);
            glBindFramebuffer(GL_FRAMEBUFFER,reflection.fbo);
            glViewport(0,0,width,height);
            glDisable(GL_FRAMEBUFFER_SRGB);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            scene.drawSkyAndGround(mirror);
            bursts.draw(mirror);
            map = {reflection.texture,mirror.projection*mirror.view};
        }
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glViewport(0,0,w,h);
        glEnable(GL_FRAMEBUFFER_SRGB);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        scene.drawSkyAndGround(view);
        water.draw(view,scene.lights(),map,time,settings);
        bursts.draw(view);
        if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Scene draw OpenGL error");
    };

    if (!visible) {
        std::filesystem::create_directories(output);
        const std::array names{"01-lake-panorama.bmp","02-shore-and-reflection.bmp","03-effects-off.bmp"};
        int w,h;
        glfwGetFramebufferSize(window.handle,&w,&h);
        for (int i=0; i<static_cast<int>(names.size()); ++i) {
            frame(i,i == 1 ? 2.71f : 2.f);
            saveBmp(output/names[i],w,h);
        }
        return;
    }

    glfwSwapInterval(1);
    while (!glfwWindowShouldClose(window.handle)) {
        glfwPollEvents();
        if (glfwGetKey(window.handle,GLFW_KEY_ESCAPE) == GLFW_PRESS) break;
        const int mode = glfwGetKey(window.handle,GLFW_KEY_2) == GLFW_PRESS ? 1 :
                         glfwGetKey(window.handle,GLFW_KEY_3) == GLFW_PRESS ? 2 : 0;
        frame(mode,static_cast<float>(glfwGetTime()));
        glfwSwapBuffers(window.handle);
    }
}
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string_view(argv[1]) == "--preview") preview(true,{});
        else if (argc == 3 && std::string_view(argv[1]) == "--capture") preview(false,argv[2]);
        else if (argc == 2 && std::string_view(argv[1]) == "--integrated") integratedPreview(true,{});
        else if (argc == 3 && std::string_view(argv[1]) == "--capture-integrated") integratedPreview(false,argv[2]);
        else return testLights();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
