#include "Fireworks.h"
#include "rendering/Reflection.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace fw;

int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[失败] " << message << '\n';
        ++failures;
    }
}

// ---------------------------------------------------------------- 纯 CPU 检查
void checkMirror() {
    View camera;
    camera.eye = {1.f, 5.f, 3.f};
    camera.projection = glm::perspective(glm::radians(55.f), 16.f / 9.f, .1f, 1000.f);
    camera.view = glm::lookAt(camera.eye, glm::vec3(-1.f, 0.f, -20.f), glm::vec3(0.f, 1.f, 0.f));

    const auto mirrored = mirrorView(camera, 0.f);
    expect(std::abs(mirrored.eye.y + camera.eye.y) < 1e-5f, "镜像相机应落在水面下方");
    expect(std::abs(mirrored.eye.x - camera.eye.x) < 1e-5f &&
           std::abs(mirrored.eye.z - camera.eye.z) < 1e-5f, "镜像相机只翻转 y");

    const auto twice = mirrorView(mirrored, 0.f);
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            expect(std::abs(twice.view[column][row] - camera.view[column][row]) < 1e-5f,
                   "连续两次镜像应回到原视图");

    const auto lifted = mirrorView(camera, 2.f);
    expect(std::abs(lifted.eye.y - (4.f - camera.eye.y)) < 1e-5f, "水面高度应参与镜像");

    ReflectionMap map;
    expect(map.texture == 0 && map.viewProjection == glm::mat4(1.f), "ReflectionMap 默认关闭");

    FramebufferView buffer;
    expect(buffer.fbo == 0 && buffer.color == 0 && buffer.depth == 0 &&
           buffer.width == 0 && buffer.height == 0, "FramebufferView 默认值");
}

// ---------------------------------------------------------------- 测试场景
constexpr int kWidth = 640, kHeight = 360;

struct Window {
    GLFWwindow* handle = nullptr;
    Window(int width, int height, bool visible) {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
        glfwWindowHint(GLFW_SAMPLES, 4);
        glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_RESIZABLE, visible ? GLFW_TRUE : GLFW_FALSE);
        handle = glfwCreateWindow(width, height, "Fireworks | Rendering Preview", nullptr, nullptr);
        if (!handle) {
            glfwTerminate();
            throw std::runtime_error("OpenGL 3.3 Core context unavailable");
        }
        glfwMakeContextCurrent(handle);
        if (!gladLoadGL(glfwGetProcAddress)) {
            glfwDestroyWindow(handle);
            glfwTerminate();
            throw std::runtime_error("GLAD initialization failed");
        }
    }
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    ~Window() {
        glfwDestroyWindow(handle);
        glfwTerminate();
    }
};

class Cube {
public:
    Cube() {
        const glm::vec3 corner[8] = {{-1, -1, -1}, {1, -1, -1}, {1, 1, -1}, {-1, 1, -1},
                                     {-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}};
        const int face[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4},
                                {2, 3, 7, 6}, {1, 2, 6, 5}, {0, 3, 7, 4}};
        std::vector<glm::vec3> vertices;
        vertices.reserve(36);
        for (const auto& quad : face) {
            vertices.push_back(corner[quad[0]]);
            vertices.push_back(corner[quad[1]]);
            vertices.push_back(corner[quad[2]]);
            vertices.push_back(corner[quad[0]]);
            vertices.push_back(corner[quad[2]]);
            vertices.push_back(corner[quad[3]]);
        }
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &buffer_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, buffer_);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertices.size() * sizeof(glm::vec3)),
                     vertices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }
    Cube(const Cube&) = delete;
    Cube& operator=(const Cube&) = delete;
    ~Cube() {
        glDeleteBuffers(1, &buffer_);
        glDeleteVertexArrays(1, &vao_);
    }
    // size 是立方体完整边长，position 是几何中心。
    void draw(Shader& shader, const View& view, glm::vec3 position, glm::vec3 size,
              glm::vec3 color, float intensity) const {
        shader.bind();
        shader.set("viewProjection", view.projection * view.view);
        shader.set("model", glm::translate(glm::mat4(1.f), position) *
                            glm::scale(glm::mat4(1.f), size * .5f));
        shader.set("color", color);
        shader.set("intensity", intensity);
        glBindVertexArray(vao_);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glBindVertexArray(0);
    }
private:
    unsigned int vao_ = 0, buffer_ = 0;
};

struct Plane {
    unsigned int vao = 0, buffer = 0;
    Plane() {
        const float vertices[] = {
            -300.f, 0.f, -300.f, 300.f, 0.f, -300.f, 300.f, 0.f, 120.f,
            -300.f, 0.f, -300.f, 300.f, 0.f, 120.f, -300.f, 0.f, 120.f};
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &buffer);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, buffer);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }
    Plane(const Plane&) = delete;
    Plane& operator=(const Plane&) = delete;
    ~Plane() {
        glDeleteBuffers(1, &buffer);
        glDeleteVertexArrays(1, &vao);
    }
};

// 一朵烟花：高亮核心加一圈火花，亮度超过 1 才会进入辉光。
struct Spark { glm::vec3 offset; float size = .4f, intensity = 2.f; };
struct Burst {
    glm::vec3 center{}, color{};
    float coreSize = 1.f, coreIntensity = 1.f;
    std::vector<Spark> sparks;
};

float scramble(float x) {
    const float value = std::sin(x * 12.9898f) * 43758.5453f;
    return value - std::floor(value);
}

// 用黄金角螺旋把火花均匀铺在球壳上，固定种子保证每次运行画面一致。
std::vector<Burst> makeBursts() {
    const glm::vec3 centers[] = {{-9.f, 13.f, -26.f}, {0.f, 19.f, -40.f}, {9.f, 10.f, -18.f}};
    const glm::vec3 colors[] = {{1.f, .45f, .10f}, {.15f, .70f, 1.f}, {1.f, .12f, .5f}};
    constexpr int kSparks = 96;
    constexpr float kGoldenAngle = 2.39996323f;
    std::vector<Burst> bursts;
    for (int b = 0; b < 3; ++b) {
        Burst burst;
        burst.center = centers[b];
        burst.color = colors[b];
        burst.coreSize = 1.6f;
        burst.coreIntensity = 7.f;
        for (int i = 0; i < kSparks; ++i) {
            const float t = (float(i) + .5f) / float(kSparks);
            const float y = 1.f - 2.f * t;
            const float radius = std::sqrt(std::max(0.f, 1.f - y * y));
            const float angle = kGoldenAngle * float(i) + float(b) * 1.7f;
            const float spread = 3.2f + 1.1f * scramble(float(i) + float(b) * 37.1f);
            Spark spark;
            spark.offset = {std::cos(angle) * radius * spread, y * spread,
                            std::sin(angle) * radius * spread};
            spark.size = .38f + .45f * scramble(float(i) * 3.7f + float(b) * 11.3f);
            // 亮度逐颗抖动，辉光半径随之变化，看起来更像真实烟花的火花团。
            spark.intensity = 1.4f + 1.8f * scramble(float(i) * 5.3f + float(b) * 19.7f);
            burst.sparks.push_back(spark);
        }
        bursts.push_back(std::move(burst));
    }
    return bursts;
}

// 水下方块只在反射通道出现，用来验证裁剪；柱子跨在水面上，裁剪前后倒影长度不同。
// 两者放在同一竖直位置，裁剪关闭时水下部分会化作水面下的“鬼影”。
const glm::vec3 underwaterPosition{18.5f, -3.2f, -12.f};
constexpr glm::vec3 underwaterSize{6.f, 6.f, 6.f};
const glm::vec3 markerPosition{13.5f, .6f, -14.f};
constexpr glm::vec3 markerSize{3.f, 8.f, 3.f};

View makeView(float aspect) {
    View view;
    view.eye = {0.f, 3.5f, 32.f};
    view.view = glm::lookAt(view.eye, glm::vec3(0.f, 5.f, -16.f), glm::vec3(0.f, 1.f, 0.f));
    view.projection = glm::perspective(glm::radians(55.f), aspect, .1f, 1000.f);
    return view;
}

// 贴近水面与柱子的机位，用于裁剪对照截图：掠射角让倒影足够明亮。
View makeClipView(float aspect) {
    View view;
    view.eye = {6.f, 3.2f, 9.f};
    view.view = glm::lookAt(view.eye, glm::vec3(14.f, 2.f, -15.f), glm::vec3(0.f, 1.f, 0.f));
    view.projection = glm::perspective(glm::radians(55.f), aspect, .1f, 1000.f);
    return view;
}

void drawSky(Shader& shader, const View& view, unsigned int vao) {
    shader.bind();
    shader.set("inverseVP", glm::inverse(view.projection * view.view));
    shader.set("eye", view.eye);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

// 把所有火花打包成一个点缓冲，一次 glDrawArrays(GL_POINTS) 画完，圆形软边靠片段着色器完成。
class SparkCloud {
public:
    explicit SparkCloud(const std::vector<Burst>& bursts) {
        std::vector<float> vertices;
        auto push = [&](glm::vec3 position, glm::vec3 color, float intensity, float size) {
            vertices.insert(vertices.end(), {position.x, position.y, position.z,
                                             color.x, color.y, color.z, intensity, size});
        };
        for (const auto& burst : bursts) {
            push(burst.center, burst.color, burst.coreIntensity, burst.coreSize * 2.2f);
            for (const auto& spark : burst.sparks)
                push(burst.center + spark.offset, burst.color, spark.intensity, spark.size);
        }
        count_ = int(vertices.size() / 8);
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &buffer_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, buffer_);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(vertices.size() * sizeof(float)),
                     vertices.data(), GL_STATIC_DRAW);
        const GLsizei stride = 8 * sizeof(float);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, nullptr);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)(7 * sizeof(float)));
        for (unsigned int i = 0; i < 4; ++i) glEnableVertexAttribArray(i);
        glBindVertexArray(0);
    }
    SparkCloud(const SparkCloud&) = delete;
    SparkCloud& operator=(const SparkCloud&) = delete;
    ~SparkCloud() {
        glDeleteBuffers(1, &buffer_);
        glDeleteVertexArrays(1, &vao_);
    }
    void draw(Shader& shader, const View& view) const {
        GLint viewport[4]{};
        glGetIntegerv(GL_VIEWPORT, viewport);
        // 世界尺寸到像素的换算系数：视口高度 / (2 · tan(半个视野角))。
        const float pixelScale = float(std::max(1, viewport[3])) /
                                 (2.f * std::tan(glm::radians(27.5f)));
        shader.bind();
        shader.set("viewProjection", view.projection * view.view);
        shader.set("pixelScale", pixelScale);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);     // 加性混合让火花叠成光团
        glDepthMask(GL_FALSE);
        glBindVertexArray(vao_);
        glDrawArrays(GL_POINTS, 0, count_);
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
private:
    unsigned int vao_ = 0, buffer_ = 0;
    int count_ = 0;
};

struct Options {
    bool reflection = true, bloom = true, hdr = true, clip = true, clipProps = false;
    float exposure = 1.f, gamma = 2.2f, bloomStrength = 1.f;
};

struct Scene {
    Window window;
    Cube cube;
    Plane plane;
    Shader cubeShader, waterShader, skyShader, sparkShader;
    PostProcessing post;
    std::vector<Burst> bursts = makeBursts();
    SparkCloud sparks{bursts};
    Scene(int width, int height, bool visible) : window(width, height, visible) {
        cubeShader.load("shaders/rendering/cube.vert", "shaders/rendering/cube.frag");
        waterShader.load("shaders/rendering/water.vert", "shaders/rendering/water.frag");
        skyShader.load("shaders/rendering/sky.vert", "shaders/rendering/sky.frag");
        sparkShader.load("shaders/rendering/spark.vert", "shaders/rendering/spark.frag");
    }
    // 反射通道不画水面；主通道按天空、烟花、水面的顺序绘制。
    // clipProps 打开时额外加入跨水面的柱子和水下物体，专门用来演示反射裁剪。
    void drawWorld(const View& view, const Options& options, bool reflectionPass) {
        drawSky(skyShader, view, plane.vao);
        sparkShader.bind();
        sparks.draw(sparkShader, view);
        if (options.clipProps) {
            cube.draw(cubeShader, view, markerPosition, markerSize, {.42f, .46f, .55f}, 1.15f);
            if (reflectionPass)
                cube.draw(cubeShader, view, underwaterPosition, underwaterSize,
                          {.26f, .3f, .4f}, 1.f);
        }
    }
    void drawWater(const View& view, const ReflectionMap& map, bool reflection, float time) {
        waterShader.bind();
        waterShader.set("viewProjection", view.projection * view.view);
        waterShader.set("reflectionProjection", map.viewProjection);
        waterShader.set("eye", view.eye);
        waterShader.set("reflectionEnabled", reflection && map.texture ? 1.f : 0.f);
        waterShader.set("rippleEnabled", 1.f);
        waterShader.set("time", time);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, reflection && map.texture ? map.texture : 0);
        glUniform1i(glGetUniformLocation(waterShader.id(), "reflectionTexture"), 0);
        glBindVertexArray(plane.vao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    void frame(const View& view, const Options& options, float time) {
        RenderSettings settings;
        settings.hdr = options.hdr;
        settings.bloom = options.bloom;
        settings.bloomStrength = options.bloomStrength;
        settings.reflection = options.reflection;
        settings.exposure = options.exposure;
        settings.gamma = options.gamma;
        post.setReflectionClip(options.clip);
        ReflectionMap map{};
        if (options.reflection) {
            const View mirrored = mirrorView(view, scene::lake);
            post.beginReflection();
            drawWorld(mirrored, options, true);
            map = post.endReflection(mirrored);
        }
        post.beginHDR();
        drawWorld(view, options, false);
        drawWater(view, map, options.reflection, time);
        post.present(settings);
        glFinish();
    }
};

// ---------------------------------------------------------------- 像素工具
std::vector<unsigned char> readScreen(int width, int height) {
    std::vector<unsigned char> pixels(std::size_t(width) * height * 3);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Screen readback failed");
    return pixels;
}

std::vector<float> readTexture(unsigned int texture, int& width, int& height) {
    glBindTexture(GL_TEXTURE_2D, texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    glBindTexture(GL_TEXTURE_2D, 0);
    unsigned int fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    std::vector<float> pixels(std::size_t(width) * height * 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_FLOAT, pixels.data());
    glDeleteFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (glGetError() != GL_NO_ERROR) throw std::runtime_error("Reflection readback failed");
    return pixels;
}

int brightness(const std::vector<unsigned char>& pixels, int x, int y, int width, int height) {
    x = std::clamp(x, 0, width - 1);
    y = std::clamp(y, 0, height - 1);
    const auto offset = std::size_t(y * width + x) * 3;
    return (pixels[offset] + pixels[offset + 1] + pixels[offset + 2]) / 3;
}

double meanBrightness(const std::vector<unsigned char>& pixels, int firstRow, int lastRow,
                      int width) {
    double sum = 0;
    std::size_t count = 0;
    for (int y = firstRow; y < lastRow; ++y)
        for (int x = 0; x < width; ++x) {
            const auto offset = std::size_t(y * width + x) * 3;
            sum += (pixels[offset] + pixels[offset + 1] + pixels[offset + 2]) / 3.0;
            ++count;
        }
    return count ? sum / count : 0;
}

// 距离投影点 (cx, cy) 内半径 inner、外半径 outer 的环形平均亮度，用来量化辉光范围。
double ringBrightness(const std::vector<unsigned char>& pixels, int cx, int cy,
                      int inner, int outer, int width, int height) {
    double sum = 0;
    std::size_t count = 0;
    for (int y = std::max(0, cy - outer); y < std::min(height, cy + outer); ++y)
        for (int x = std::max(0, cx - outer); x < std::min(width, cx + outer); ++x) {
            const int dx = x - cx, dy = y - cy;
            const int distance2 = dx * dx + dy * dy;
            if (distance2 < inner * inner || distance2 > outer * outer) continue;
            const auto offset = std::size_t(y * width + x) * 3;
            sum += (pixels[offset] + pixels[offset + 1] + pixels[offset + 2]) / 3.0;
            ++count;
        }
    return count ? sum / count : 0;
}

std::size_t saturatedPixels(const std::vector<unsigned char>& pixels) {
    std::size_t count = 0;
    for (std::size_t i = 0; i + 2 < pixels.size(); i += 3)
        if (pixels[i] >= 254 && pixels[i + 1] >= 254 && pixels[i + 2] >= 254) ++count;
    return count;
}
// 统计反射纹理中超过阈值的像素，用来区分裁剪开关两种状态。
std::size_t litTexels(const std::vector<float>& pixels, float threshold) {
    std::size_t count = 0;
    for (std::size_t i = 0; i + 2 < pixels.size(); i += 4)
        if (pixels[i] > threshold && pixels[i + 1] > threshold && pixels[i + 2] > threshold)
            ++count;
    return count;
}

float peakTexel(const std::vector<float>& pixels) {
    float peak = 0.f;
    for (std::size_t i = 0; i + 2 < pixels.size(); i += 4)
        peak = std::max(peak, std::max(pixels[i], std::max(pixels[i + 1], pixels[i + 2])));
    return peak;
}

double centroidRow(const std::vector<float>& pixels, int width, int height, float threshold) {
    double sum = 0, weighted = 0;
    for (std::size_t i = 0; i + 2 < pixels.size(); i += 4) {
        const float value = pixels[i] + pixels[i + 1] + pixels[i + 2];
        if (value > threshold) {
            const std::size_t index = i / 4;
            weighted += value;
            sum += value * double(index / std::size_t(width));
        }
    }
    return weighted > 0 ? sum / weighted : -1;
}

bool project(const View& view, glm::vec3 point, int width, int height, int& x, int& y) {
    const glm::vec4 clip = view.projection * view.view * glm::vec4(point, 1.f);
    if (clip.w <= 0.f) return false;
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    x = int((ndc.x * .5f + .5f) * width);
    y = int((ndc.y * .5f + .5f) * height);
    return ndc.x > -1.f && ndc.x < 1.f && ndc.y > -1.f && ndc.y < 1.f;
}

void saveBmp(const std::filesystem::path& path, int width, int height) {
    const std::uint32_t stride = (3 * width + 3) & ~3u;
    const std::uint32_t size = stride * height;
    std::vector<char> pixels(size);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());
    std::ofstream file(path, std::ios::binary);
    auto number = [&](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) file.put(char((value >> (8 * i)) & 255));
    };
    file.write("BM", 2);
    number(54 + size, 4); number(0, 4); number(54, 4);
    number(40, 4); number(std::uint32_t(width), 4); number(std::uint32_t(height), 4);
    number(1, 2); number(24, 2); number(0, 4); number(size, 4);
    for (int i = 0; i < 4; ++i) number(0, 4);
    file.write(pixels.data(), std::streamsize(pixels.size()));
    if (!file) throw std::runtime_error("Screenshot write failed: " + path.string());
}

// ---------------------------------------------------------------- 绘制状态快照
struct State {
    bool depthTest = false, depthMask = false, blend = false, cull = false, clipDistance = false;
    int viewport[4]{}, frontFace = 0, activeTexture = 0, program = 0;
};

State readState() {
    State state;
    state.depthTest = glIsEnabled(GL_DEPTH_TEST) == GL_TRUE;
    GLboolean mask = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
    state.depthMask = mask == GL_TRUE;
    state.blend = glIsEnabled(GL_BLEND) == GL_TRUE;
    state.cull = glIsEnabled(GL_CULL_FACE) == GL_TRUE;
    state.clipDistance = glIsEnabled(GL_CLIP_DISTANCE0) == GL_TRUE;
    glGetIntegerv(GL_VIEWPORT, state.viewport);
    glGetIntegerv(GL_FRONT_FACE, &state.frontFace);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &state.activeTexture);
    glGetIntegerv(GL_CURRENT_PROGRAM, &state.program);
    return state;
}

void expectSameState(const State& base, const std::string& when) {
    const State now = readState();
    expect(now.depthTest == base.depthTest, when + "：深度测试应保持调用方状态");
    expect(now.depthMask == base.depthMask, when + "：深度遮罩应保持调用方状态");
    expect(now.blend == base.blend, when + "：混合应保持调用方状态");
    expect(now.cull == base.cull, when + "：剔除应保持调用方状态");
    expect(now.clipDistance == base.clipDistance, when + "：裁剪距离应保持调用方状态");
    expect(now.frontFace == base.frontFace, when + "：绕序应恢复调用方原值");
    expect(now.activeTexture == base.activeTexture, when + "：活动纹理单元应保持调用方状态");
    expect(now.program == base.program, when + "：当前程序应保持调用方状态");
    for (int i = 0; i < 4; ++i)
        expect(now.viewport[i] == base.viewport[i], when + "：视口应保持调用方状态");
}

// ---------------------------------------------------------------- OpenGL 检查
int checkRendering() {
    Scene scene(kWidth, kHeight, false);
    scene.post.resize(kWidth, kHeight);
    const View view = makeView(float(kWidth) / kHeight);
    const View mirrored = mirrorView(view, scene::lake);

    // 反射贴图尺寸与矩阵约定
    ReflectionMap map{};
    {
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, markerPosition, markerSize, {1.f, 1.f, 1.f}, 2.f);
        map = scene.post.endReflection(mirrored);
    }
    expect(map.texture != 0, "反射通道应返回纹理");
    expect(map.viewProjection == mirrored.projection * mirrored.view,
           "反射矩阵应为镜像视图的 projection × view");
    int mapWidth = 0, mapHeight = 0;
    glBindTexture(GL_TEXTURE_2D, map.texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &mapWidth);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &mapHeight);
    glBindTexture(GL_TEXTURE_2D, 0);
    expect(mapWidth == kWidth / 2 && mapHeight == kHeight / 2, "反射纹理应为半分辨率");

    // 朝向：反射纹理的行号应直接对应裁剪空间 y，不做垂直翻转
    {
        int x = 0, y = 0;
        expect(project(mirrored, markerPosition, mapWidth, mapHeight, x, y), "柱子应落在反射视锥内");
        const auto pixels = readTexture(map.texture, mapWidth, mapHeight);
        const double row = centroidRow(pixels, mapWidth, mapHeight, .05f);
        expect(row > 0 && std::abs(row - double(y)) < 12.0,
               "反射纹理的纵向应直接对应裁剪空间 y，不做垂直翻转");
    }

    // 水下裁剪：水下几何在开启裁剪时不得进入反射图，关闭后必须重新出现
    std::size_t litClipped = 0, litUnclipped = 0;
    {
        scene.post.setReflectionClip(true);
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, underwaterPosition, underwaterSize,
                        {1.f, 1.f, 1.f}, 2.f);
        const auto clipped = scene.post.endReflection(mirrored);
        int width = 0, height = 0;
        const auto pixels = readTexture(clipped.texture, width, height);
        litClipped = litTexels(pixels, .02f);
        expect(peakTexel(pixels) < .02f, "gl_ClipDistance 应裁掉水面以下的反射几何");
    }
    {
        scene.post.setReflectionClip(false);
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, underwaterPosition, underwaterSize,
                        {1.f, 1.f, 1.f}, 2.f);
        const auto visible = scene.post.endReflection(mirrored);
        int width = 0, height = 0;
        const auto pixels = readTexture(visible.texture, width, height);
        litUnclipped = litTexels(pixels, .02f);
        expect(peakTexel(pixels) > .5f, "关闭裁剪后水面以下的几何应出现在反射图中");
        expect(litUnclipped > litClipped, "关闭裁剪应比开启裁剪留下更多水下反射像素");
    }
    // 跨水面的柱子：裁剪只保留露出水面的上半段
    {
        scene.post.setReflectionClip(true);
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, markerPosition, markerSize,
                        {1.f, 1.f, 1.f}, 2.f);
        int width = 0, height = 0;
        const auto clipped = readTexture(scene.post.endReflection(mirrored).texture, width, height);
        const std::size_t clippedLit = litTexels(clipped, .05f);
        scene.post.setReflectionClip(false);
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, markerPosition, markerSize,
                        {1.f, 1.f, 1.f}, 2.f);
        const auto whole = readTexture(scene.post.endReflection(mirrored).texture, width, height);
        const std::size_t wholeLit = litTexels(whole, .05f);
        expect(clippedLit > 0, "柱子露出水面的部分应保留在反射图中");
        expect(wholeLit > std::size_t(double(clippedLit) * 1.3),
               "关闭裁剪后柱子水下部分也应进入反射图");
        scene.post.setReflectionClip(true);
    }

    // Verify that Bloom returns the blend parameters present at the call to present().
    {
        scene.post.beginHDR();
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_DST_ALPHA);
        glBlendEquationSeparate(GL_FUNC_REVERSE_SUBTRACT, GL_FUNC_SUBTRACT);
        glBlendColor(.1f, .2f, .3f, .4f);
        scene.post.present(RenderSettings{});

        GLint srcRgb, dstRgb, srcAlpha, dstAlpha, equationRgb, equationAlpha;
        GLfloat color[4];
        glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
        glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
        glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
        glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);
        glGetFloatv(GL_BLEND_COLOR, color);
        expect(srcRgb == GL_SRC_ALPHA && dstRgb == GL_ONE_MINUS_SRC_ALPHA &&
               srcAlpha == GL_ONE && dstAlpha == GL_ONE_MINUS_DST_ALPHA &&
               equationRgb == GL_FUNC_REVERSE_SUBTRACT && equationAlpha == GL_FUNC_SUBTRACT &&
               std::abs(color[0] - .1f) < .001f && std::abs(color[1] - .2f) < .001f &&
               std::abs(color[2] - .3f) < .001f && std::abs(color[3] - .4f) < .001f,
               "Bloom must restore blend factors, equations and color");

        glBlendFunc(GL_ONE, GL_ZERO);
        glBlendEquation(GL_FUNC_ADD);
        glBlendColor(0.f, 0.f, 0.f, 0.f);
    }

    // 完整画面：先把绘制状态设为调用方的常见配置，再验证通道结束后原样交还
    Options options;
    {
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glFrontFace(GL_CCW);
        glDisable(GL_CLIP_DISTANCE0);
        glUseProgram(0);
        glActiveTexture(GL_TEXTURE0);
        glViewport(0, 0, kWidth, kHeight);
        const State base = readState();
        scene.frame(view, options, 1.4f);
        expectSameState(base, "present 之后");
        expect(glGetError() == GL_NO_ERROR, "完整帧不应产生 GL 错误");
    }
    const auto glow = readScreen(kWidth, kHeight);
    int coreX = 0, coreY = 0;
    expect(project(view, scene.bursts[1].center, kWidth, kHeight, coreX, coreY), "中心烟花应可见");
    expect(brightness(glow, coreX, coreY, kWidth, kHeight) > 200, "HDR 色调映射后核心应保持高亮");

    options.bloom = false;
    scene.frame(view, options, 1.4f);
    const auto plain = readScreen(kWidth, kHeight);
    // 整幅画面的均值被大片夜空稀释，改为量化核心周围的光晕环
    const double haloOn = ringBrightness(glow, coreX, coreY, 4, 20, kWidth, kHeight);
    const double haloOff = ringBrightness(plain, coreX, coreY, 4, 20, kWidth, kHeight);
    expect(haloOn > haloOff + 3.0, "开启 Bloom 后高光周围应出现明显更亮的光晕");
    expect(meanBrightness(glow, 0, kHeight, kWidth) >=
           meanBrightness(plain, 0, kHeight, kWidth), "开启 Bloom 不应让整幅画面变暗");

    // 辉光强度 0 应与关闭 Bloom 等效
    options.bloom = true;
    options.bloomStrength = 0.f;
    scene.frame(view, options, 1.4f);
    const auto zeroStrength = readScreen(kWidth, kHeight);
    expect(std::abs(meanBrightness(zeroStrength, 0, kHeight, kWidth) -
                    meanBrightness(plain, 0, kHeight, kWidth)) < .6,
           "辉光强度 0 应与关闭 Bloom 等效");
    options.bloomStrength = 1.f;

    options.bloom = false;
    options.reflection = false;
    scene.frame(view, options, 1.4f);
    const auto noReflection = readScreen(kWidth, kHeight);
    const double waterWith = meanBrightness(plain, 0, kHeight / 2, kWidth);
    const double waterWithout = meanBrightness(noReflection, 0, kHeight / 2, kWidth);
    expect(waterWith > waterWithout + 2.0, "开启反射后水面应明显变亮");

    // 曝光参数应作用于最终输出
    options.bloom = true;
    options.reflection = true;
    options.exposure = .25f;
    scene.frame(view, options, 1.4f);
    const auto dim = readScreen(kWidth, kHeight);
    expect(meanBrightness(dim, 0, kHeight, kWidth) <
           meanBrightness(glow, 0, kHeight, kWidth) - 2.0, "降低曝光后画面应变暗");

    // Gamma 只做一次：gamma 越大画面越亮
    options.exposure = 1.f;
    options.gamma = 1.f;
    scene.frame(view, options, 1.4f);
    const auto gammaOne = readScreen(kWidth, kHeight);
    options.gamma = 3.f;
    scene.frame(view, options, 1.4f);
    const auto gammaThree = readScreen(kWidth, kHeight);
    expect(meanBrightness(gammaOne, 0, kHeight, kWidth) <
               meanBrightness(glow, 0, kHeight, kWidth) &&
           meanBrightness(gammaThree, 0, kHeight, kWidth) >
               meanBrightness(glow, 0, kHeight, kWidth), "Gamma 应在两个方向上都单调生效");

    // 关闭 HDR 的高光被成片截断，开启后由曲线压缩到更小面积
    options.gamma = 2.2f;
    options.exposure = 2.f;
    options.hdr = false;
    scene.frame(view, options, 1.4f);
    const auto clippedHdr = readScreen(kWidth, kHeight);
    options.hdr = true;
    scene.frame(view, options, 1.4f);
    const auto tonedHdr = readScreen(kWidth, kHeight);
    expect(saturatedPixels(clippedHdr) > saturatedPixels(tonedHdr) + 32,
           "关闭 HDR 时高光应成片削顶，开启后只保留极亮核心");
    options.exposure = 1.f;

    // 绕序：调用方使用 GL_CW 时，反射通道结束后必须原样恢复
    {
        glEnable(GL_CULL_FACE);
        glFrontFace(GL_CW);
        scene.post.beginReflection();
        scene.post.endReflection(mirrored);
        GLint face = 0;
        glGetIntegerv(GL_FRONT_FACE, &face);
        expect(face == GL_CW, "开启剔除且原始绕序为 CW 时，endReflection 应恢复 CW");
        expect(glIsEnabled(GL_CULL_FACE) == GL_TRUE, "endReflection 不应改变剔除开关");
        glDisable(GL_CULL_FACE);
        glFrontFace(GL_CCW);
    }

    // 尺寸与生命周期：反复重建、多实例共存、冷实例都不应报错
    {
        const std::pair<int, int> sizes[] = {{1, 1}, {360, 640}, {1600, 1200}, {kWidth, kHeight}};
        for (const auto& size : sizes) {
            scene.post.resize(size.first, size.second);
            expect(glGetError() == GL_NO_ERROR, "resize 到任意尺寸不应产生 GL 错误");
        }
        PostProcessing extra;
        extra.resize(64, 36);
        {
            PostProcessing second;
            second.resize(64, 36);
            RenderSettings settings;
            second.present(settings);
        }
        RenderSettings settings;
        extra.present(settings);
        expect(glGetError() == GL_NO_ERROR, "多实例共存与析构不应产生 GL 错误");
    }
    scene.frame(view, options, 1.4f);
    expect(glGetError() == GL_NO_ERROR, "多实例销毁后仍应能正常出帧");

    // 未调用 resize 时 present 不应崩溃，零尺寸 resize 应被忽略
    {
        PostProcessing cold;
        RenderSettings settings;
        cold.resize(0, 0);
        cold.resize(-4, -3);
        cold.present(settings);
        expect(glGetError() == GL_NO_ERROR, "冷实例的零尺寸 resize 与 present 不应报错");
    }
    return failures;
}

// ---------------------------------------------------------------- 截图与预览
void capture(const std::filesystem::path& directory) {
    std::filesystem::create_directories(directory);
    constexpr int width = 1280, height = 720;
    Scene scene(width, height, false);
    scene.post.resize(width, height);
    const View view = makeView(float(width) / height);
    Options options;

    scene.frame(view, options, 1.4f);
    saveBmp(directory / "01-reflection-bloom.bmp", width, height);

    options.bloom = false;
    scene.frame(view, options, 1.4f);
    saveBmp(directory / "02-bloom-off.bmp", width, height);

    options.bloom = true;
    options.reflection = false;
    scene.frame(view, options, 1.4f);
    saveBmp(directory / "03-reflection-off.bmp", width, height);

    // 同一机位、同一几何，只切换水下裁剪：柱子倒影长度与水下鬼影会明显不同
    const View clipView = makeClipView(float(width) / height);
    options.reflection = true;
    options.clipProps = true;
    options.clip = true;
    scene.frame(clipView, options, 1.4f);
    saveBmp(directory / "04-underwater-clip.bmp", width, height);

    options.clip = false;
    scene.frame(clipView, options, 1.4f);
    saveBmp(directory / "05-underwater-clip-off.bmp", width, height);
}

int preview() {
    Scene scene(1280, 720, true);
    int width = 0, height = 0;
    glfwGetFramebufferSize(scene.window.handle, &width, &height);
    scene.post.resize(width, height);
    Options options;
    std::cout << "1 开关 Bloom，2 开关反射，3 开关 HDR，4 加入跨水面柱子与水下方块，Esc 退出\n";
    bool previous[4]{};
    while (!glfwWindowShouldClose(scene.window.handle)) {
        glfwPollEvents();
        glfwGetFramebufferSize(scene.window.handle, &width, &height);
        if (!width || !height) {
            glfwWaitEventsTimeout(.1);
            continue;
        }
        scene.post.resize(width, height);
        auto key = [&](int code) {
            return glfwGetKey(scene.window.handle, code) == GLFW_PRESS;
        };
        if (key(GLFW_KEY_ESCAPE)) break;
        struct Toggle { int code; bool* flag; };
        Toggle toggles[4] = {{GLFW_KEY_1, &options.bloom}, {GLFW_KEY_2, &options.reflection},
                             {GLFW_KEY_3, &options.hdr}, {GLFW_KEY_4, &options.clipProps}};
        for (int i = 0; i < 4; ++i) {
            const bool pressed = key(toggles[i].code);
            if (pressed && !previous[i]) *toggles[i].flag = !*toggles[i].flag;
            previous[i] = pressed;
        }
        const View view = makeView(float(width) / height);
        scene.frame(view, options, float(glfwGetTime()));
        glfwSwapBuffers(scene.window.handle);
    }
    return failures;
}
} // namespace

int main(int argc, char** argv) {
    try {
        checkMirror();
        if (failures) return 1;
        if (argc > 1) {
            const std::string_view mode = argv[1];
            if (mode == "--preview") return preview();
            if (mode == "--capture") {
                capture(argc > 2 ? std::filesystem::path(argv[2])
                                 : std::filesystem::path("capture"));
                return failures;
            }
            if (mode == "--check") return checkRendering();
        }
        std::cout << "CPU 检查通过。--check 运行 OpenGL 检查，--capture <目录> 导出截图，"
                     "--preview 打开预览\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
