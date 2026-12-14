#include "Passes.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Shader.h"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace fw::detail {
namespace {
constexpr float kThreshold = .85f;   // 与粒子 brightness 4 配套，暗部不进辉光
constexpr float kKnee = .5f;         // 阈值软过渡，避免硬边闪烁

struct Resources {
    Shader bright, blur, tonemap;
    unsigned int vao = 0;
    std::array<unsigned int,2> fbo{}, texture{};
    int width = 0, height = 0;
    GLint sceneLocation = -1, thresholdLocation = -1, kneeLocation = -1;
    GLint imageLocation = -1, dxLocation = -1, dyLocation = -1;
    GLint tonemapScene = -1, tonemapGlow = -1, hasGlowLocation = -1, hdrLocation = -1;
    GLint exposureLocation = -1, gammaLocation = -1, strengthLocation = -1;

    Resources() {
        bright.load("shaders/rendering/screen.vert", "shaders/rendering/bright.frag");
        blur.load("shaders/rendering/screen.vert", "shaders/rendering/blur.frag");
        tonemap.load("shaders/rendering/screen.vert", "shaders/rendering/tonemap.frag");
        glGenVertexArrays(1, &vao);
        auto location = [](const Shader& shader, const char* name) {
            return glGetUniformLocation(shader.id(), name);
        };
        sceneLocation = location(bright, "scene");
        thresholdLocation = location(bright, "threshold");
        kneeLocation = location(bright, "knee");
        imageLocation = location(blur, "image");
        dxLocation = location(blur, "dx");
        dyLocation = location(blur, "dy");
        tonemapScene = location(tonemap, "scene");
        tonemapGlow = location(tonemap, "glow");
        hasGlowLocation = location(tonemap, "hasGlow");
        hdrLocation = location(tonemap, "hdr");
        exposureLocation = location(tonemap, "exposure");
        gammaLocation = location(tonemap, "gamma");
        strengthLocation = location(tonemap, "bloomStrength");
    }

    ~Resources() {
        destroyBloom();
        if (vao) glDeleteVertexArrays(1, &vao);
    }

    void destroyBloom() {
        glDeleteFramebuffers(2, fbo.data());
        glDeleteTextures(2, texture.data());
        fbo = {};
        texture = {};
        width = height = 0;
    }

    void ensureBloom(int w, int h) {
        if (w == width && h == height && fbo[0]) return;
        destroyBloom();
        width = w;
        height = h;
        for (int i = 0; i < 2; ++i) {
            glGenTextures(1, &texture[i]);
            glBindTexture(GL_TEXTURE_2D, texture[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &fbo[i]);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture[i], 0);
            const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glBindTexture(GL_TEXTURE_2D, 0);
            if (status != GL_FRAMEBUFFER_COMPLETE)
                throw std::runtime_error("Bloom framebuffer incomplete: shaders/rendering");
        }
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }
};

// 用裸指针保存，避免静态析构在上下文销毁后调用 GL。
Resources* resources = nullptr;
int users = 0;

Resources& acquire() {
    if (!resources) {
        if (!glfwGetCurrentContext())
            throw std::runtime_error("Rendering passes require an OpenGL context");
        resources = new Resources();
    }
    return *resources;
}

void releaseResources() {
    if (!resources) return;
    if (!glfwGetCurrentContext()) {
        resources = nullptr;   // 上下文已销毁，宁可泄漏也不再调用 GL
        return;
    }
    delete resources;
    resources = nullptr;
}

void prepareScreenState() {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);
}
} // namespace

unsigned int blurHighlights(unsigned int hdrTexture, int passes) {
    if (!hdrTexture) return 0;
    auto& r = acquire();
    GLint width = 0, height = 0;
    glBindTexture(GL_TEXTURE_2D, hdrTexture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (width <= 0 || height <= 0) return 0;
    passes = std::clamp(passes, 0, 8);
    const int w = std::max(1, width / 2), h = std::max(1, height / 2);
    r.ensureBloom(w, h);
    prepareScreenState();

    glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[0]);
    glViewport(0, 0, w, h);
    r.bright.bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrTexture);
    glUniform1i(r.sceneLocation, 0);
    glUniform1f(r.thresholdLocation, kThreshold);
    glUniform1f(r.kneeLocation, kKnee);
    r.draw();

    r.blur.bind();
    glUniform1i(r.imageLocation, 0);
    for (int i = 0; i < passes; ++i) {
        // 逐轮放大步长（递进式模糊），用同样次数的高斯得到更宽更柔的光晕。
        const float step = std::pow(1.5f, float(i));
        glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[1]);
        glViewport(0, 0, w, h);
        glBindTexture(GL_TEXTURE_2D, r.texture[0]);
        glUniform1f(r.dxLocation, step / float(w));
        glUniform1f(r.dyLocation, 0.f);
        r.draw();

        glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[0]);
        glViewport(0, 0, w, h);
        glBindTexture(GL_TEXTURE_2D, r.texture[1]);
        glUniform1f(r.dxLocation, 0.f);
        glUniform1f(r.dyLocation, step / float(h));
        r.draw();
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);      // 把活动纹理单元交还给调用方
    return r.texture[0];
}

void toneMap(unsigned int scene, unsigned int glow, const RenderSettings& settings) {
    if (!scene) return;
    auto& r = acquire();
    prepareScreenState();
    r.tonemap.bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene);
    glUniform1i(r.tonemapScene, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, glow);
    glUniform1i(r.tonemapGlow, 1);
    glUniform1i(r.hasGlowLocation, glow ? 1 : 0);
    glUniform1i(r.hdrLocation, settings.hdr ? 1 : 0);
    glUniform1f(r.exposureLocation, std::clamp(settings.exposure, .01f, 100.f));
    // gamma 大于 1 变暗、小于 1 变亮，两端都留出面板可调范围；辉光强度设上界防过曝。
    glUniform1f(r.gammaLocation, std::clamp(settings.gamma, .5f, 4.f));
    glUniform1f(r.strengthLocation, std::clamp(settings.bloomStrength, 0.f, 8.f));
    r.draw();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void retainPasses() {
    ++users;
}

void releasePasses() {
    if (users > 0) --users;
    if (users > 0) return;      // 还有存活的 PostProcessing，保留共享资源
    releaseResources();
}
} // namespace fw::detail
