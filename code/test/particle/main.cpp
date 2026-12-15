#include "Fireworks.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

// ---------------------------------------------------------------------------
// 成员二单元测试（直接链接成员三真实 effects/*.cpp 验证集成）
// + 五模块联调预览（--preview）与离屏验收截图（--capture）
// ---------------------------------------------------------------------------
namespace {

using namespace fw;

#define CHECK(expr)                                                            \
    do {                                                                       \
        if (!(expr)) {                                                         \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " -> "    \
                      << #expr << '\n';                                        \
            return 1;                                                          \
        }                                                                      \
    } while (0)

template <typename Fn>
bool throwsInvalidArg(Fn&& fn) {
    try {
        fn();
        return false;
    } catch (const std::invalid_argument&) {
        return true;
    }
}

// 测试 1：校验非法发射参数和负步长均抛出 std::invalid_argument
int testValidation() {
    ParticleSystem ps;
    FireworkConfig bad{};
    bad.count = 0;
    CHECK(throwsInvalidArg([&] { ps.launch(bad, 0.0); }));
    bad = FireworkConfig{};
    bad.speed = -5.f;
    CHECK(throwsInvalidArg([&] { ps.launch(bad, 0.0); }));
    bad = FireworkConfig{};
    bad.height = 0.f;
    CHECK(throwsInvalidArg([&] { ps.launch(bad, 0.0); }));
    CHECK(throwsInvalidArg([&] { ps.update(-0.01f, 0.0, RenderSettings{}); }));
    CHECK(ps.particleCount() == 0);
    return 0;
}

// 测试 2：验证 20m / 40m / 60m 三种高度下升空顶点精度、单次爆炸事件和完整寿命回收
int testAscentAndPrimaryBurst() {
    const std::array<float, 3> heights{20.f, 40.f, 60.f};
    const float dt = static_cast<float>(Timer::step);

    for (float h : heights) {
        ParticleSystem ps;
        FireworkConfig cfg{};
        cfg.origin = glm::vec3(5.f, 0.f, -10.f);
        cfg.color = glm::vec3(1.f, 0.35f, 0.1f);
        cfg.count = 300;
        cfg.speed = 18.f;
        cfg.height = h;
        cfg.secondary = false;

        const LaunchEvent le = ps.launch(cfg, 1.25);
        CHECK(le.position == cfg.origin);
        CHECK(le.color == cfg.color);
        CHECK(le.type == cfg.type);
        CHECK(le.time == 1.25);
        CHECK(le.intensity > 0.f && le.radius > 0.f);
        CHECK(ps.particleCount() == 1);

        RenderSettings rs{};
        rs.trails = false;

        double simTime = 1.25;
        Explosions allBursts;
        for (int step = 0; step < 1200; ++step) {
            simTime += dt;
            auto ev = ps.update(dt, simTime, rs);
            allBursts.insert(allBursts.end(), ev.begin(), ev.end());
            if (!allBursts.empty()) break;
        }

        CHECK(allBursts.size() == 1);
        const auto& burst = allBursts.front();
        CHECK(!burst.secondary);
        CHECK(burst.color == cfg.color);
        CHECK(burst.type == cfg.type);
        CHECK(burst.intensity > 0.f && burst.radius > 0.f);
        CHECK(std::abs(burst.position.x - cfg.origin.x) < 1e-3f);
        CHECK(std::abs(burst.position.z - cfg.origin.z) < 1e-3f);
        CHECK(std::abs(burst.position.y - (cfg.origin.y + h)) < 0.75f);
        CHECK(ps.particleCount() == static_cast<std::size_t>(cfg.count));

        // 推进至全部火花自然消散，确认无重复爆炸且粒子数归零
        for (int step = 0; step < 1200 && ps.particleCount() > 0; ++step) {
            simTime += dt;
            auto ev = ps.update(dt, simTime, rs);
            CHECK(ev.empty());
        }
        CHECK(ps.particleCount() == 0);
    }
    return 0;
}

// 测试 3：验证拖尾开关、reset 清空以及落水即时回收（链接成员三真实 Trail）
int testGravityDragAndTrails() {
    ParticleSystem ps;
    FireworkConfig cfg{};
    cfg.count = 120;
    cfg.height = 35.f;
    cfg.secondary = false;

    RenderSettings withTrails{};
    withTrails.trails = true;
    RenderSettings noTrails{};
    noTrails.trails = false;

    const float dt = static_cast<float>(Timer::step);
    double t = 0.0;

    // 开启拖尾时，粒子峰值应显著超过主火花数量
    ps.launch(cfg, t);
    std::size_t peakWithTrails = 0;
    for (int i = 0; i < 600; ++i) {
        t += dt;
        ps.update(dt, t, withTrails);
        peakWithTrails = std::max(peakWithTrails, ps.particleCount());
    }
    CHECK(peakWithTrails > static_cast<std::size_t>(cfg.count) + 50);

    // reset 应立即清空全部火箭与粒子
    ps.reset();
    CHECK(ps.particleCount() == 0);

    // 关闭拖尾时，峰值不应超过主火花数
    ps.launch(cfg, 0.0);
    t = 0.0;
    std::size_t peakNoTrails = 0;
    for (int i = 0; i < 600; ++i) {
        t += dt;
        ps.update(dt, t, noTrails);
        peakNoTrails = std::max(peakNoTrails, ps.particleCount());
    }
    CHECK(peakNoTrails == static_cast<std::size_t>(cfg.count));

    // 低空爆炸的火花落入湖面（y < 0）后应被及时回收
    ps.reset();
    FireworkConfig lowCfg{};
    lowCfg.origin = glm::vec3(0.f, 0.f, 0.f);
    lowCfg.height = 2.f;
    lowCfg.count = 80;
    lowCfg.speed = 6.f;
    ps.launch(lowCfg, 0.0);
    t = 0.0;
    for (int i = 0; i < 600; ++i) {
        t += dt;
        ps.update(dt, t, noTrails);
    }
    CHECK(ps.particleCount() == 0);
    return 0;
}

// 测试 4：验证二次爆炸正常触发且不会发生递归连环爆炸（链接成员三真实 SecondaryBurst）
int testSecondaryBurstNoRecursion() {
    ParticleSystem ps;
    FireworkConfig cfg{};
    cfg.count = 160;
    cfg.height = 38.f;
    cfg.secondary = true;

    RenderSettings rs{};
    rs.trails = false;

    const float dt = static_cast<float>(Timer::step);
    double t = 0.0;
    ps.launch(cfg, t);

    int primaryCount = 0;
    int secondaryCount = 0;
    for (int i = 0; i < 1800; ++i) {
        t += dt;
        auto events = ps.update(dt, t, rs);
        for (const auto& e : events) {
            if (e.secondary) ++secondaryCount;
            else ++primaryCount;
        }
        if (i > 400 && ps.particleCount() == 0) break;
    }

    CHECK(primaryCount == 1);
    CHECK(secondaryCount > 0 && secondaryCount <= 8);
    CHECK(ps.particleCount() == 0);
    return 0;
}

// 测试 5：24 朵烟花并发压力测试，验证容量上限约束与最终完全回收
int testMultiFireworkStress() {
    ParticleSystem ps;
    RenderSettings rs{};
    rs.trails = true;
    const float dt = static_cast<float>(Timer::step);

    const std::array<FireworkType, 5> types{
        FireworkType::Sphere, FireworkType::Ring, FireworkType::Heart,
        FireworkType::Willow, FireworkType::Spiral};
    for (int i = 0; i < 24; ++i) {
        FireworkConfig cfg{};
        cfg.type = types[static_cast<std::size_t>(i) % types.size()];
        cfg.origin = glm::vec3(-40.f + 3.5f * i, 0.f, -20.f + (i % 4) * 8.f);
        cfg.count = 600;
        cfg.height = 28.f + (i % 5) * 4.f;
        cfg.secondary = (i % 3 == 0);
        ps.launch(cfg, 0.0);
    }
    CHECK(ps.particleCount() == 24);

    double t = 0.0;
    std::size_t peak = 0;
    int bursts = 0;
    for (int i = 0; i < 1600; ++i) {
        t += dt;
        auto ev = ps.update(dt, t, rs);
        bursts += static_cast<int>(ev.size());
        peak = std::max(peak, ps.particleCount());
        CHECK(ps.particleCount() <= 65536);
    }
    CHECK(bursts >= 24);
    CHECK(peak >= 10000);
    CHECK(ps.particleCount() == 0);
    return 0;
}

// 测试 6：验证发射入口 launch() 严格受 65536 总预算限制及满额处理策略
int testLaunchBudgetCap() {
    // 场景 A：纯火箭塞满 65536 上限后，再发射必须被拒绝且返回 intensity=0
    {
        ParticleSystem ps;
        FireworkConfig cfg{};
        cfg.height = 40.f;
        cfg.count = 10;

        for (std::size_t i = 0; i < 65536; ++i) {
            const LaunchEvent ev = ps.launch(cfg, 0.0);
            CHECK(ev.intensity > 0.f);
        }
        CHECK(ps.particleCount() == 65536);

        for (int extra = 0; extra < 16; ++extra) {
            const LaunchEvent rejected = ps.launch(cfg, 0.0);
            CHECK(ps.particleCount() == 65536);
            CHECK(rejected.intensity == 0.f);
            CHECK(rejected.radius == 0.f);
        }
    }

    // 场景 B：爆炸与拖尾占满 65536 上限时，新发射应优先回收旧拖尾并成功发射（仍 <= 65536）
    {
        ParticleSystem ps;
        RenderSettings rs{};
        rs.trails = true;
        const float dt = static_cast<float>(Timer::step);

        FireworkConfig cfg{};
        cfg.height = 10.f;
        cfg.count = 500;
        cfg.secondary = false;
        for (int i = 0; i < 120; ++i) {
            ps.launch(cfg, 0.0);
        }

        double t = 0.0;
        for (int step = 0; step < 400 && ps.particleCount() < 65536; ++step) {
            t += dt;
            (void)ps.update(dt, t, rs);
        }
        CHECK(ps.particleCount() == 65536);

        const LaunchEvent ev = ps.launch(cfg, t);
        CHECK(ev.intensity > 0.f);
        CHECK(ps.particleCount() == 65536);
    }
    return 0;
}

int runUnitTests() {
    if (int rc = testValidation()) return rc;
    if (int rc = testAscentAndPrimaryBurst()) return rc;
    if (int rc = testGravityDragAndTrails()) return rc;
    if (int rc = testSecondaryBurstNoRecursion()) return rc;
    if (int rc = testMultiFireworkStress()) return rc;
    if (int rc = testLaunchBudgetCap()) return rc;
    std::cout << "[PASS] All particle + effects integration unit tests passed.\n";
    return 0;
}

// ---------------------------------------------------------------------------
// 五模块联调工具（core + particle + effects + scene + rendering）
// ---------------------------------------------------------------------------
struct PreviewWindow {
    GLFWwindow* handle = nullptr;
    PreviewWindow(int w, int h, bool visible) {
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
        glfwWindowHint(GLFW_VISIBLE, visible ? GLFW_TRUE : GLFW_FALSE);
        glfwWindowHint(GLFW_SAMPLES, 4);
        handle = glfwCreateWindow(w, h, "Fireworks | 5-Module Integration Preview", nullptr, nullptr);
        if (!handle) {
            glfwTerminate();
            throw std::runtime_error("OpenGL 3.3 Core window creation failed");
        }
        glfwMakeContextCurrent(handle);
        if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_3_3) {
            glfwDestroyWindow(handle);
            glfwTerminate();
            throw std::runtime_error("GLAD initialization failed");
        }
    }
    ~PreviewWindow() {
        if (handle) glfwDestroyWindow(handle);
        glfwTerminate();
    }
};

// 将当前默认帧缓冲保存为无压缩 24 位 BMP
void saveBmp(const std::filesystem::path& path, int w, int h) {
    const std::uint32_t stride = (3u * static_cast<std::uint32_t>(w) + 3u) & ~3u;
    const std::uint32_t dataSize = stride * static_cast<std::uint32_t>(h);
    std::vector<char> pixels(dataSize);
    glReadBuffer(GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, w, h, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());

    std::ofstream file(path, std::ios::binary);
    auto putLE = [&](std::uint32_t value, int bytes) {
        for (int i = 0; i < bytes; ++i) {
            file.put(static_cast<char>((value >> (8 * i)) & 0xFFu));
        }
    };
    file.write("BM", 2);
    putLE(54u + dataSize, 4);
    putLE(0u, 4);
    putLE(54u, 4);
    putLE(40u, 4);
    putLE(static_cast<std::uint32_t>(w), 4);
    putLE(static_cast<std::uint32_t>(h), 4);
    putLE(1u, 2);
    putLE(24u, 2);
    putLE(0u, 4);
    putLE(dataSize, 4);
    for (int i = 0; i < 4; ++i) putLE(0u, 4);
    file.write(pixels.data(), static_cast<std::streamsize>(pixels.size()));
    if (!file) throw std::runtime_error("Failed to write screenshot");
}

// 按 docs/API.md 与 frame.cpp 约定执行完整五模块渲染管线
void renderIntegratedFrame(const View& view, float simTime, const RenderSettings& rs,
                           const ParticleSystem& ps, const Scene& scene,
                           const Water& water, PostProcessing& post) {
    ReflectionMap map{};
    if (rs.reflection) {
        const View mirror = mirrorView(view, scene::lake);
        post.beginReflection();
        scene.drawSkyAndGround(mirror);
        // particle.vert 已写入 gl_ClipDistance[0] = worldPos.y，直接与地形共用反射裁剪
        ps.draw(mirror);
        map = post.endReflection(mirror);
    }

    post.beginHDR();
    scene.drawSkyAndGround(view);
    water.draw(view, scene.lights(), map, simTime, rs);
    ps.draw(view);
    post.present(rs);

    if (glGetError() != GL_NO_ERROR) {
        throw std::runtime_error("OpenGL error during integrated frame");
    }
}

// 构造分布在湖面上空的多配色、多形状烟花配置
FireworkConfig makeShowcaseConfig(int slot) {
    static const std::array<glm::vec3, 6> palette{
        glm::vec3(1.00f, 0.36f, 0.08f), // 炽焰橙金
        glm::vec3(0.15f, 0.72f, 1.00f), // 电光青蓝
        glm::vec3(1.00f, 0.14f, 0.48f), // 霓虹玫红
        glm::vec3(1.00f, 0.82f, 0.25f), // 垂柳流金
        glm::vec3(0.45f, 1.00f, 0.35f), // 荧光翠绿
        glm::vec3(0.75f, 0.30f, 1.00f), // 星云紫光
    };
    static const std::array<FireworkType, 5> shapes{
        FireworkType::Sphere, FireworkType::Ring, FireworkType::Heart,
        FireworkType::Willow, FireworkType::Spiral};

    FireworkConfig cfg{};
    cfg.type = shapes[static_cast<std::size_t>(slot) % shapes.size()];
    cfg.color = palette[static_cast<std::size_t>(slot) % palette.size()];
    const float lane = static_cast<float>(slot % 5) - 2.f;
    cfg.origin = glm::vec3(lane * 16.f, 0.f, -28.f + static_cast<float>((slot % 3) * 10));
    cfg.count = 650;
    cfg.speed = 19.f;
    cfg.height = 31.f + static_cast<float>((slot * 5) % 12);
    cfg.secondary = (slot % 2 == 0);
    return cfg;
}

// 读回反射纹理以验证 particle.vert 的 gl_ClipDistance[0] 裁剪确实生效
void verifyReflectionClip(PostProcessing& post, const View& view) {
    Particle underwater{};
    underwater.kind = ParticleKind::Spark;
    underwater.position = glm::vec3(0.f, -6.f, -20.f);
    underwater.color = glm::vec3(1.f, 0.2f, 0.2f);
    underwater.size = 2.0f;
    underwater.alpha = 1.0f;
    underwater.brightness = 8.0f;

    const View mirror = mirrorView(view, scene::lake);
    post.setReflectionClip(true);
    post.beginReflection();
    drawParticles(mirror, {underwater});
    const ReflectionMap clipped = post.endReflection(mirror);
    if (!clipped.texture) throw std::runtime_error("Missing reflection texture");

    int tw = 0, th = 0;
    glBindTexture(GL_TEXTURE_2D, clipped.texture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
    glBindTexture(GL_TEXTURE_2D, 0);

    GLuint readFbo = 0;
    glGenFramebuffers(1, &readFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, readFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, clipped.texture, 0);
    std::vector<float> texels(static_cast<std::size_t>(tw) * th * 4);
    glReadPixels(0, 0, tw, th, GL_RGBA, GL_FLOAT, texels.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &readFbo);

    float peak = 0.f;
    for (std::size_t i = 0; i + 2 < texels.size(); i += 4) {
        peak = std::max({peak, texels[i], texels[i + 1], texels[i + 2]});
    }
    if (peak > 0.05f) {
        throw std::runtime_error("Underwater particle leaked into reflection pass");
    }
}

// 离屏验证裁剪并生成 3 张五模块联调截图
int runCapture(const std::filesystem::path& outputDir) {
    constexpr int w = 1280, h = 720;
    PreviewWindow win(w, h, false);

    Camera camera;
    camera.reset();
    camera.setMode(CameraMode::Free);

    ParticleSystem ps;
    Scene scene;
    Water water;
    PostProcessing post;
    post.resize(w, h);

    RenderSettings rs{};
    rs.hdr = true;
    rs.bloom = true;
    rs.bloomStrength = 0.78f;
    rs.reflection = true;
    rs.ripples = true;
    rs.dynamicLighting = true;
    rs.trails = true;
    rs.twinkle = true;
    rs.gradient = false; // 保留各烟花高饱和主色以便清晰辨认联调效果

    const View view = camera.view(static_cast<float>(w) / static_cast<float>(h));
    verifyReflectionClip(post, view);

    const float dt = static_cast<float>(Timer::step);
    double simTime = 0.0;
    auto advanceSteps = [&](int n) {
        for (int i = 0; i < n; ++i) {
            simTime += dt;
            const auto events = ps.update(dt, simTime, rs);
            scene.update(dt, events, rs.dynamicLighting);
        }
    };

    std::filesystem::create_directories(outputDir);
    auto renderAndSave = [&](const char* name) {
        const std::size_t countBefore = ps.particleCount();
        renderIntegratedFrame(view, static_cast<float>(simTime), rs, ps, scene, water, post);
        if (ps.particleCount() != countBefore) {
            throw std::runtime_error("ParticleSystem::draw mutated particleCount");
        }
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        int brightPixels = 0;
        for (std::size_t i = 0; i < px.size(); i += 4) {
            if (px[i] > 180 || px[i + 1] > 180 || px[i + 2] > 180) ++brightPixels;
        }
        if (brightPixels < 50) {
            throw std::runtime_error(std::string("Integrated frame too dark: ") + name);
        }
        saveBmp(outputDir / name, w, h);
    };

    // 截图 1：五枚礼花弹升空与拖尾（含湖面倒影）
    for (int i = 0; i < 5; ++i) {
        ps.launch(makeShowcaseConfig(i), simTime);
    }
    advanceSteps(165);
    renderAndSave("01-ascent-trails.bmp");

    // 截图 2：五种形状同时绽放 + 地面动态点光源 + 湖面倒影波纹 + HDR Bloom
    advanceSteps(205);
    renderAndSave("02-multi-burst.bmp");

    // 截图 3：多烟花齐射 + 二次爆炸 + 湖面闪烁倒影
    for (int i = 0; i < 5; ++i) {
        FireworkConfig cfg = makeShowcaseConfig(i + 1);
        cfg.origin.x = -34.f + 17.f * static_cast<float>(i);
        cfg.origin.z = -30.f + static_cast<float>((i % 2) * 14);
        cfg.height = 29.f + 5.f * static_cast<float>(i % 3);
        ps.launch(cfg, simTime);
    }
    advanceSteps(360);
    renderAndSave("03-salvo-secondary.bmp");

    std::cout << "[PASS] Verified reflection clipping & captured 3 integrated screenshots.\n";
    return 0;
}

// 五模块联调交互式预览窗口
int runPreview() {
    PreviewWindow win(scene::width, scene::height, true);
    glfwSwapInterval(1);

    Camera camera;
    camera.reset();
    camera.setMode(CameraMode::Free);
    glfwSetWindowUserPointer(win.handle, &camera);
    glfwSetScrollCallback(win.handle, [](GLFWwindow* w, double, double dy) {
        static_cast<Camera*>(glfwGetWindowUserPointer(w))->zoom(static_cast<float>(dy));
    });

    ParticleSystem ps;
    Scene scene;
    Water water;
    PostProcessing post;

    int initW = 0, initH = 0;
    glfwGetFramebufferSize(win.handle, &initW, &initH);
    post.resize(initW, initH);

    RenderSettings rs{};
    rs.hdr = true;
    rs.bloom = true;
    rs.bloomStrength = 0.78f;
    rs.reflection = true;
    rs.ripples = true;
    rs.dynamicLighting = true;
    rs.trails = true;
    rs.twinkle = true;
    rs.gradient = false;

    Timer timer;
    for (int i = 0; i < 3; ++i) ps.launch(makeShowcaseConfig(i), 0.0);

    bool autoLaunch = true;
    double nextAuto = 1.6;
    int counter = 3;
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(win.handle, &mx, &my);

    std::array<bool, 512> prevKey{};
    auto keyPressed = [&](int k) {
        bool down = glfwGetKey(win.handle, k) == GLFW_PRESS;
        bool edge = down && !prevKey[static_cast<std::size_t>(k)];
        prevKey[static_cast<std::size_t>(k)] = down;
        return edge;
    };

    std::cout << "5-Module Preview Controls:\n"
              << "  [Space] Launch  [1-5] Shapes  [B] 5-Salvo  [G] Auto  [T] Trails\n"
              << "  [H] HDR+Bloom  [M] Water Reflection  [L] Dynamic Lights  [C] Color Gradient\n"
              << "  [R] Reset  [WASD/QE + RMB + Scroll] Camera  [Esc] Quit\n";

    while (!glfwWindowShouldClose(win.handle)) {
        glfwPollEvents();
        if (keyPressed(GLFW_KEY_ESCAPE)) break;
        if (keyPressed(GLFW_KEY_SPACE)) ps.launch(makeShowcaseConfig(counter++), timer.time());
        if (keyPressed(GLFW_KEY_B)) {
            for (int i = 0; i < 5; ++i) ps.launch(makeShowcaseConfig(counter++), timer.time());
        }
        if (keyPressed(GLFW_KEY_G)) autoLaunch = !autoLaunch;
        if (keyPressed(GLFW_KEY_T)) rs.trails = !rs.trails;
        if (keyPressed(GLFW_KEY_H)) { rs.hdr = !rs.hdr; rs.bloom = rs.hdr; }
        if (keyPressed(GLFW_KEY_M)) rs.reflection = !rs.reflection;
        if (keyPressed(GLFW_KEY_L)) rs.dynamicLighting = !rs.dynamicLighting;
        if (keyPressed(GLFW_KEY_C)) rs.gradient = !rs.gradient;
        if (keyPressed(GLFW_KEY_R)) {
            ps.reset();
            scene.reset();
            nextAuto = timer.time() + 0.5;
        }
        for (int i = 0; i < 5; ++i) {
            if (keyPressed(GLFW_KEY_1 + i)) {
                FireworkConfig cfg = makeShowcaseConfig(counter++);
                cfg.type = static_cast<FireworkType>(i);
                ps.launch(cfg, timer.time());
            }
        }

        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(win.handle, &fbW, &fbH);
        if (fbW <= 0 || fbH <= 0) {
            glfwWaitEventsTimeout(0.05);
            timer.tick();
            continue;
        }
        post.resize(fbW, fbH);

        const float elapsed = timer.tick();
        const float dt = std::min(0.1f, elapsed);

        double u = 0.0, v = 0.0;
        glfwGetCursorPos(win.handle, &u, &v);
        if (glfwGetMouseButton(win.handle, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) {
            camera.rotate(static_cast<float>(u - mx) * 0.004f, static_cast<float>(my - v) * 0.004f);
        }
        mx = u;
        my = v;

        auto keyDown = [&](int k) { return glfwGetKey(win.handle, k) == GLFW_PRESS; };
        glm::vec3 moveDir(
            static_cast<float>(keyDown(GLFW_KEY_D) - keyDown(GLFW_KEY_A)),
            static_cast<float>(keyDown(GLFW_KEY_E) - keyDown(GLFW_KEY_Q)),
            static_cast<float>(keyDown(GLFW_KEY_W) - keyDown(GLFW_KEY_S)));
        if (glm::length(moveDir) > 0.f) {
            camera.move(glm::normalize(moveDir) * dt * camera.settings.speed);
        }

        const int steps = timer.advance(elapsed);
        const double stepDt = Timer::step;
        double simTime = timer.time() - static_cast<double>(steps) * stepDt;
        for (int s = 0; s < steps; ++s) {
            simTime += stepDt;
            if (autoLaunch && simTime >= nextAuto) {
                ps.launch(makeShowcaseConfig(counter++), simTime);
                nextAuto = simTime + 1.25;
            }
            const auto events = ps.update(static_cast<float>(stepDt), simTime, rs);
            scene.update(static_cast<float>(stepDt), events, rs.dynamicLighting);
        }

        const View view = camera.view(static_cast<float>(fbW) / static_cast<float>(fbH));
        renderIntegratedFrame(view, static_cast<float>(simTime), rs, ps, scene, water, post);
        glfwSwapBuffers(win.handle);
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        namespace fs = std::filesystem;
        const fs::path captureDir = (argc == 3 && std::string_view(argv[1]) == "--capture")
            ? fs::absolute(fs::path(argv[2])) : fs::path{};
        if (!fs::exists("shaders/particle/particle.vert") ||
            !fs::exists("shaders/scene/water.vert") ||
            !fs::exists("shaders/rendering/tonemap.frag")) {
#ifdef _WIN32
            wchar_t exeBuf[32768];
            const DWORD len = GetModuleFileNameW(nullptr, exeBuf, 32768);
            const fs::path exeDir = len ? fs::path(exeBuf).parent_path() : fs::path{};
#else
            const fs::path exeDir = fs::weakly_canonical(fs::path(argv[0])).parent_path();
#endif
            if (!exeDir.empty() && fs::exists(exeDir / "shaders/particle/particle.vert")) {
                fs::current_path(exeDir);
            } else if (fs::exists("code/shaders/particle/particle.vert")) {
                fs::current_path("code");
            }
        }
        if (argc == 2 && std::string_view(argv[1]) == "--preview") {
            return runPreview();
        }
        if (!captureDir.empty()) {
            return runCapture(captureDir);
        }
        return runUnitTests();
    } catch (const std::exception& error) {
        std::cerr << "[ERROR] " << error.what() << '\n';
        return 1;
    }
}
