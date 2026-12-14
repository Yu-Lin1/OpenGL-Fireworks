#include "PostProcessing.h"
#include "Passes.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <stdexcept>
#include <string>

namespace fw {
namespace {
constexpr int kBloomPasses = 4;   // 半分辨率链上四次双向高斯，覆盖约 30 像素光晕

bool contextAlive() {
    return glfwGetCurrentContext() != nullptr;
}

void makeTexture(unsigned int& texture, int width, int height) {
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void makeDepth(unsigned int& buffer, int width, int height, int samples) {
    glGenRenderbuffers(1, &buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, buffer);
    if (samples > 0)
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT24, width, height);
    else
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void makeColorBuffer(unsigned int& buffer, int width, int height, int samples) {
    glGenRenderbuffers(1, &buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, buffer);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA16F, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

unsigned int linkFramebuffer(unsigned int colorTexture, unsigned int colorBuffer,
                             unsigned int depth, const char* label) {
    unsigned int fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (colorTexture)
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTexture, 0);
    else
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, colorBuffer);
    if (depth)
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &fbo);
        throw std::runtime_error(std::string("Framebuffer incomplete: ") + label);
    }
    return fbo;
}
} // namespace

struct PostProcessing::Impl {
    int width = 0, height = 0, reflectWidth = 0, reflectHeight = 0, samples = 0;
    unsigned int reflectionFbo = 0, reflectionColor = 0, reflectionDepth = 0;
    unsigned int hdrFbo = 0, hdrColor = 0, hdrDepth = 0;   // 多重采样时是 renderbuffer
    unsigned int resolveFbo = 0, resolveColor = 0;
    bool reflectionActive = false, flipFrontFace = false, clipWater = true;

    void destroy() {
        if (!contextAlive()) {
            reflectionFbo = hdrFbo = resolveFbo = 0;
            width = height = 0;
            return;
        }
        glDeleteFramebuffers(1, &reflectionFbo);
        glDeleteTextures(1, &reflectionColor);
        glDeleteRenderbuffers(1, &reflectionDepth);
        glDeleteFramebuffers(1, &hdrFbo);
        glDeleteRenderbuffers(1, &hdrColor);
        glDeleteRenderbuffers(1, &hdrDepth);
        glDeleteFramebuffers(1, &resolveFbo);
        glDeleteTextures(1, &resolveColor);
        reflectionFbo = reflectionColor = reflectionDepth = 0;
        hdrFbo = hdrColor = hdrDepth = resolveFbo = resolveColor = 0;
        width = height = 0;
    }

    bool ready() const { return hdrFbo != 0 && resolveColor != 0; }

    void create(int w, int h) {
        width = std::max(1, w);
        height = std::max(1, h);
        reflectWidth = std::max(1, width / 2);
        reflectHeight = std::max(1, height / 2);
        GLint maxSamples = 0;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        samples = std::min(4, int(std::max(0, maxSamples)));

        makeTexture(resolveColor, width, height);
        resolveFbo = linkFramebuffer(resolveColor, 0, 0, "rendering/resolve");

        if (samples > 1) {
            makeColorBuffer(hdrColor, width, height, samples);
            makeDepth(hdrDepth, width, height, samples);
            hdrFbo = linkFramebuffer(0, hdrColor, hdrDepth, "rendering/hdr");
        } else {
            samples = 0;
            makeTexture(hdrColor, width, height);
            makeDepth(hdrDepth, width, height, 0);
            hdrFbo = linkFramebuffer(hdrColor, 0, hdrDepth, "rendering/hdr");
        }

        makeTexture(reflectionColor, reflectWidth, reflectHeight);
        makeDepth(reflectionDepth, reflectWidth, reflectHeight, 0);
        reflectionFbo = linkFramebuffer(reflectionColor, 0, reflectionDepth, "rendering/reflection");

        glDisable(GL_FRAMEBUFFER_SRGB);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
};

PostProcessing::PostProcessing() : impl_(std::make_unique<Impl>()) {
    detail::retainPasses();
}
PostProcessing::~PostProcessing() {
    impl_->destroy();
    detail::releasePasses();
}

void PostProcessing::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;      // 最小化时跳过
    auto& s = *impl_;
    if (s.width == width && s.height == height && s.ready()) return;
    s.destroy();
    try {
        s.create(width, height);
    } catch (...) {
        s.destroy();
        throw;
    }
}

void PostProcessing::setReflectionClip(bool enabled) {
    impl_->clipWater = enabled;
}

void PostProcessing::beginReflection() {
    auto& s = *impl_;
    if (!s.ready()) {
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT, viewport);
        if (viewport[2] > 0 && viewport[3] > 0) resize(viewport[2], viewport[3]);
        if (!s.ready()) return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, s.reflectionFbo);
    glViewport(0, 0, s.reflectWidth, s.reflectHeight);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDepthMask(GL_TRUE);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    s.flipFrontFace = glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    if (s.flipFrontFace) glFrontFace(GL_CW);    // 镜像矩阵翻转绕序
    if (s.clipWater) glEnable(GL_CLIP_DISTANCE0);
    s.reflectionActive = true;
}

ReflectionMap PostProcessing::endReflection(const View& mirrored) {
    auto& s = *impl_;
    ReflectionMap map{};
    if (!s.reflectionActive) return map;
    s.reflectionActive = false;
    if (s.clipWater) glDisable(GL_CLIP_DISTANCE0);
    if (s.flipFrontFace) glFrontFace(GL_CCW);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, s.width, s.height);
    map.texture = s.reflectionColor;
    map.viewProjection = mirrored.projection * mirrored.view;
    return map;
}

void PostProcessing::beginHDR() {
    auto& s = *impl_;
    if (!s.ready()) {
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT, viewport);
        if (viewport[2] > 0 && viewport[3] > 0) resize(viewport[2], viewport[3]);
    }
    if (!s.ready()) return;      // 没有可用目标时让调用方直接画到默认帧缓冲
    glBindFramebuffer(GL_FRAMEBUFFER, s.hdrFbo);
    glViewport(0, 0, s.width, s.height);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_CLIP_DISTANCE0);
    glDepthMask(GL_TRUE);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
}

void PostProcessing::present(const RenderSettings& settings) {
    auto& s = *impl_;
    if (!s.ready()) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        return;
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, s.hdrFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s.resolveFbo);
    glBlitFramebuffer(0, 0, s.width, s.height, 0, 0, s.width, s.height,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    const unsigned int glow = settings.bloom
        ? detail::blurHighlights(s.resolveColor, kBloomPasses) : 0;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, s.width, s.height);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    detail::toneMap(s.resolveColor, glow, settings);
    glDepthMask(GL_TRUE);
}
} // namespace fw
