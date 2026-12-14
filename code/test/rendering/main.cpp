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
    void draw(Shader& shader, const View& view, glm::vec3 position, float size,
              glm::vec3 color, float intensity) const {
        shader.bind();
        shader.set("viewProjection", view.projection * view.view);
        shader.set("model", glm::translate(glm::mat4(1.f), position) *
                            glm::scale(glm::mat4(1.f), glm::vec3(size * .5f)));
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

struct Pillar { glm::vec3 position, color; float size, intensity; };

const Pillar pillars[] = {
    {{-9.f, 18.f, -26.f}, {1.f, .45f, .10f}, 2.2f, 4.0f},
    {{0.f, 25.f, -40.f}, {.15f, .70f, 1.f}, 2.6f, 4.5f},
    {{9.f, 15.f, -18.f}, {1.f, .12f, .50f}, 2.0f, 4.0f}};
constexpr glm::vec3 underwaterPosition{0.f, -9.f, -24.f};
constexpr float underwaterSize = 3.4f;

View makeView(float aspect) {
    View view;
    view.eye = {0.f, 7.f, 34.f};
    view.view = glm::lookAt(view.eye, glm::vec3(0.f, 9.f, -12.f), glm::vec3(0.f, 1.f, 0.f));
    view.projection = glm::perspective(glm::radians(55.f), aspect, .1f, 1000.f);
    return view;
}

void drawPillars(Cube& cube, Shader& shader, const View& view) {
    for (const auto& pillar : pillars)
        cube.draw(shader, view, pillar.position, pillar.size, pillar.color, pillar.intensity);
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

void drawWater(Shader& shader, const View& view, const ReflectionMap& map, Plane& plane,
               bool reflection, float time) {
    shader.bind();
    shader.set("viewProjection", view.projection * view.view);
    shader.set("reflectionProjection", map.viewProjection);
    shader.set("eye", view.eye);
    shader.set("reflectionEnabled", reflection && map.texture ? 1.f : 0.f);
    shader.set("rippleEnabled", 1.f);
    shader.set("time", time);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, reflection && map.texture ? map.texture : 0);
    glUniform1i(glGetUniformLocation(shader.id(), "reflectionTexture"), 0);
    glBindVertexArray(plane.vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

struct Options {
    bool reflection = true, bloom = true, hdr = true, underwater = false, clip = true;
    float exposure = 1.f, gamma = 2.2f, bloomStrength = 1.f;
};

struct Scene {
    Window window;
    Cube cube;
    Plane plane;
    Shader cubeShader, waterShader, skyShader;
    PostProcessing post;
    Scene(int width, int height, bool visible) : window(width, height, visible) {
        cubeShader.load("shaders/rendering/cube.vert", "shaders/rendering/cube.frag");
        waterShader.load("shaders/rendering/water.vert", "shaders/rendering/water.frag");
        skyShader.load("shaders/rendering/sky.vert", "shaders/rendering/sky.frag");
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
            glEnable(GL_DEPTH_TEST);
            drawSky(skyShader, mirrored, plane.vao);
            drawPillars(cube, cubeShader, mirrored);
            if (options.underwater)
                cube.draw(cubeShader, mirrored, underwaterPosition, underwaterSize,
                          {1.f, 1.f, 1.f}, 2.f);
            map = post.endReflection(mirrored);
        }
        post.beginHDR();
        drawSky(skyShader, view, plane.vao);
        drawPillars(cube, cubeShader, view);
        drawWater(waterShader, view, map, plane, options.reflection, time);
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
        drawPillars(scene.cube, scene.cubeShader, mirrored);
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

    // 水下裁剪：只画水下物体时反射图应保持全黑
    {
        scene.post.setReflectionClip(true);
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, underwaterPosition, underwaterSize,
                        {1.f, 1.f, 1.f}, 2.f);
        const auto clipped = scene.post.endReflection(mirrored);
        int width = 0, height = 0;
        const auto pixels = readTexture(clipped.texture, width, height);
        float peak = 0.f;
        for (std::size_t i = 0; i < pixels.size(); i += 4)
            peak = std::max(peak, std::max(pixels[i], std::max(pixels[i + 1], pixels[i + 2])));
        expect(peak < .02f, "gl_ClipDistance 应裁掉水面以下的反射几何");
    }
    // 对照：水面以上的物体必须出现在反射图中
    {
        scene.post.beginReflection();
        scene.cube.draw(scene.cubeShader, mirrored, pillars[1].position, pillars[1].size,
                        pillars[1].color, pillars[1].intensity);
        const auto visibleMap = scene.post.endReflection(mirrored);
        int width = 0, height = 0;
        const auto pixels = readTexture(visibleMap.texture, width, height);
        float peak = 0.f;
        for (std::size_t i = 0; i < pixels.size(); i += 4)
            peak = std::max(peak, std::max(pixels[i], std::max(pixels[i + 1], pixels[i + 2])));
        expect(peak > .5f, "水面以上的几何应出现在反射图中");
    }

    // 完整画面：高光不削顶、辉光增亮、反射给水面带来色彩
    Options options;
    scene.frame(view, options, 1.2f);
    const auto glow = readScreen(kWidth, kHeight);
    int coreX = 0, coreY = 0;
    expect(project(view, pillars[1].position, kWidth, kHeight, coreX, coreY), "中心烟花应可见");
    expect(brightness(glow, coreX, coreY, kWidth, kHeight) > 200, "HDR 色调映射后核心应保持高亮");

    options.bloom = false;
    scene.frame(view, options, 1.2f);
    const auto plain = readScreen(kWidth, kHeight);
    expect(meanBrightness(glow, 0, kHeight, kWidth) >
           meanBrightness(plain, 0, kHeight, kWidth) + .5, "开启 Bloom 后整幅画面应更亮");

    options.bloom = false;
    options.reflection = false;
    scene.frame(view, options, 1.2f);
    const auto noReflection = readScreen(kWidth, kHeight);
    const double waterWith = meanBrightness(plain, 0, kHeight / 2, kWidth);
    const double waterWithout = meanBrightness(noReflection, 0, kHeight / 2, kWidth);
    expect(waterWith > waterWithout + 2.0, "开启反射后水面应明显变亮");

    // 曝光参数应作用于最终输出
    options.bloom = true;
    options.reflection = true;
    options.exposure = .25f;
    scene.frame(view, options, 1.2f);
    const auto dim = readScreen(kWidth, kHeight);
    expect(meanBrightness(dim, 0, kHeight, kWidth) <
           meanBrightness(glow, 0, kHeight, kWidth) - 2.0, "降低曝光后画面应变暗");

    // 未调用 resize 时 present 不应崩溃，零尺寸 resize 应被忽略
    {
        PostProcessing cold;
        RenderSettings settings;
        cold.resize(0, 0);
        cold.resize(-4, -3);
        cold.present(settings);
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

    scene.frame(view, options, 1.2f);
    saveBmp(directory / "01-reflection-bloom.bmp", width, height);

    options.bloom = false;
    scene.frame(view, options, 1.2f);
    saveBmp(directory / "02-bloom-off.bmp", width, height);

    options.bloom = true;
    options.reflection = false;
    scene.frame(view, options, 1.2f);
    saveBmp(directory / "03-reflection-off.bmp", width, height);

    options.reflection = true;
    options.underwater = true;
    scene.frame(view, options, 1.2f);
    saveBmp(directory / "04-underwater-clip.bmp", width, height);
}

int preview() {
    Scene scene(1280, 720, true);
    int width = 0, height = 0;
    glfwGetFramebufferSize(scene.window.handle, &width, &height);
    scene.post.resize(width, height);
    Options options;
    std::cout << "1 开关 Bloom，2 开关反射，3 开关 HDR，Esc 退出\n";
    bool previous[3]{};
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
        Toggle toggles[] = {{GLFW_KEY_1, &options.bloom}, {GLFW_KEY_2, &options.reflection},
                            {GLFW_KEY_3, &options.hdr}};
        for (int i = 0; i < 3; ++i) {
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
