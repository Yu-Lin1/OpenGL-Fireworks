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
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

// ---------------------------------------------------------------------------
// 成员三（effects）接口的确定性测试桩：
// 仅在 test_particle 中提供，使单元测试可独立、稳定地编译运行，且在成员三
// 合并前后均不会产生重复定义冲突；正式 Fireworks 主程序将直接链接成员三的实现。
// ---------------------------------------------------------------------------
namespace fw {

namespace {
constexpr float kPi = 3.14159265358979323846f;

std::mt19937 makeRng(std::uint32_t seed) {
    return std::mt19937(seed ? seed : 0xA5A5A5A5u);
}
} // namespace

// 按烟花类型生成初始火花（用于单元测试与成员二独立视觉预览）
std::vector<Particle> makePattern(const FireworkConfig& config,
                                  glm::vec3 center, std::uint32_t seed) {
    std::mt19937 rng = makeRng(seed);
    std::uniform_real_distribution<float> uni01(0.f, 1.f);
    std::uniform_real_distribution<float> jitter(0.86f, 1.14f);

    std::vector<Particle> sparks;
    sparks.reserve(static_cast<std::size_t>(config.count));

    const int n = config.count;
    // 开启二次爆炸时，每隔一定步长挑选最多 8 颗主火花作为子母弹母体
    const int secondaryStride = std::max(1, n / 8);

    for (int i = 0; i < n; ++i) {
        Particle p{};
        p.kind = ParticleKind::Spark;
        p.position = center;
        p.color = config.color;
        p.age = 0.f;
        p.lifetime = 1.9f + 0.8f * uni01(rng);
        p.size = 0.13f;
        p.alpha = 1.f;
        p.brightness = 4.2f;
        p.drag = 0.65f;
        p.secondary = config.secondary && (i % secondaryStride == 0) && (i / secondaryStride < 8);

        const float frac = (static_cast<float>(i) + 0.5f) / static_cast<float>(n);
        glm::vec3 dir{0.f, 1.f, 0.f};

        switch (config.type) {
            case FireworkType::Ring: {
                // 带一定倾角的三维圆环，保证从正面视角可见立体感
                const float theta = 2.f * kPi * frac;
                dir = glm::vec3(std::cos(theta), 0.12f * (uni01(rng) - 0.5f), std::sin(theta));
                const float tilt = 0.45f;
                const float y = dir.y * std::cos(tilt) - dir.z * std::sin(tilt);
                const float z = dir.y * std::sin(tilt) + dir.z * std::cos(tilt);
                dir = glm::normalize(glm::vec3(dir.x, y, z));
                p.velocity = dir * (config.speed * (0.94f + 0.12f * uni01(rng)));
                break;
            }
            case FireworkType::Heart: {
                // 经典参数心形曲线
                const float t = 2.f * kPi * frac;
                const float hx = 16.f * std::pow(std::sin(t), 3.f);
                const float hy = 13.f * std::cos(t) - 5.f * std::cos(2.f * t)
                               - 2.f * std::cos(3.f * t) - std::cos(4.f * t);
                const float hz = 2.2f * (uni01(rng) - 0.5f);
                p.velocity = glm::vec3(hx, hy, hz) * (config.speed / 16.f);
                break;
            }
            case FireworkType::Willow: {
                // 柳树形：较柔和初速 + 较长寿命，依靠重力自然垂落
                const float u = 1.f - 2.f * frac;
                const float r = std::sqrt(std::max(0.f, 1.f - u * u));
                const float phi = 2.3999632f * static_cast<float>(i);
                dir = glm::vec3(r * std::cos(phi), u, r * std::sin(phi));
                p.velocity = dir * (config.speed * 0.72f * jitter(rng));
                p.lifetime = 3.0f + 0.9f * uni01(rng);
                p.drag = 0.45f;
                p.brightness = 4.6f;
                break;
            }
            case FireworkType::Spiral: {
                // 球面螺旋轨迹分布
                const float theta = 8.f * kPi * frac;
                const float u = 1.f - 2.f * frac;
                const float r = std::sqrt(std::max(0.f, 1.f - u * u));
                dir = glm::vec3(r * std::cos(theta), u, r * std::sin(theta));
                p.velocity = dir * (config.speed * (0.65f + 0.5f * frac));
                break;
            }
            case FireworkType::Sphere:
            default: {
                // 黄金角斐波那契球面采样，保证球形烟花各方向分布均匀饱满
                const float u = 1.f - 2.f * frac;
                const float r = std::sqrt(std::max(0.f, 1.f - u * u));
                const float phi = 2.3999632f * static_cast<float>(i);
                dir = glm::vec3(r * std::cos(phi), u, r * std::sin(phi));
                p.velocity = dir * (config.speed * jitter(rng));
                break;
            }
        }
        sparks.push_back(p);
    }
    return sparks;
}

// 模拟成员三的外观特效与拖尾发射，验证 ParticleSystem 的延迟拖尾合并机制
void applyEffects(Particle& particle, float dt, const RenderSettings& settings,
                  std::vector<Particle>& newTrails) {
    if (settings.twinkle && particle.lifetime > 0.f) {
        const float phase = particle.age * 24.f + particle.position.x * 1.7f + particle.position.z;
        const float shimmer = 0.72f + 0.28f * std::sin(phase);
        particle.alpha *= shimmer;
    }

    if (settings.trails && dt > 0.f && particle.alpha > 0.15f) {
        // 按粒子年龄分桶定时生成拖尾，保证在不同步长下密度一致
        const float step = 0.045f;
        const int prevBucket = static_cast<int>((particle.age - dt) / step);
        const int currBucket = static_cast<int>(particle.age / step);
        if (currBucket > prevBucket) {
            Particle trail{};
            trail.kind = ParticleKind::Trail;
            trail.position = particle.position;
            trail.velocity = particle.velocity * 0.15f;
            trail.acceleration = glm::vec3(0.f);
            trail.color = particle.color;
            trail.age = 0.f;
            trail.lifetime = 0.38f;
            trail.size = particle.size * 0.65f;
            trail.alpha = particle.alpha * 0.55f;
            trail.brightness = particle.brightness * 0.45f;
            trail.drag = 2.0f;
            trail.secondary = false;
            newTrails.push_back(trail);
        }
    }
}

// 模拟二次爆炸子火花生成（特意将子火花 secondary 置为 true，用来验证 ParticleSystem 会强制清零防递归）
std::vector<Particle> secondaryBurst(const ExplosionEvent& event, std::uint32_t seed) {
    std::mt19937 rng = makeRng(seed);
    std::uniform_real_distribution<float> uni01(0.f, 1.f);
    constexpr int count = 24;
    std::vector<Particle> out;
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        const float frac = (static_cast<float>(i) + 0.5f) / static_cast<float>(count);
        const float u = 1.f - 2.f * frac;
        const float r = std::sqrt(std::max(0.f, 1.f - u * u));
        const float phi = 2.3999632f * static_cast<float>(i);

        Particle p{};
        p.kind = ParticleKind::Spark;
        p.position = event.position;
        p.velocity = glm::vec3(r * std::cos(phi), u, r * std::sin(phi)) * (8.5f + 2.5f * uni01(rng));
        p.color = glm::mix(event.color, glm::vec3(1.f, 0.92f, 0.72f), 0.45f);
        p.age = 0.f;
        p.lifetime = 0.9f + 0.35f * uni01(rng);
        p.size = 0.09f;
        p.alpha = 1.f;
        p.brightness = 4.0f;
        p.drag = 1.1f;
        p.secondary = true; // 测试用：期望被 ParticleSystem::update 强制清除为 false
        out.push_back(p);
    }
    return out;
}

} // namespace fw

// ---------------------------------------------------------------------------
// 自动化单元测试 + 独立交互预览（--preview）与离屏截图（--capture）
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

// 测试 3：验证拖尾开关、reset 清空以及落水即时回收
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

// 测试 4：验证二次爆炸正常触发且不会发生递归连环爆炸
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
    std::cout << "[PASS] All particle system unit tests passed.\n";
    return 0;
}

// ---------------------------------------------------------------------------
// OpenGL 独立可视化预览与自动截图工具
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
        handle = glfwCreateWindow(w, h, "Fireworks | Particle System Preview (Member 2)", nullptr, nullptr);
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

// 将当前 OpenGL 帧缓冲像素保存为无压缩 24 位 BMP 图片
void saveBmp(const std::filesystem::path& path, int w, int h) {
    const std::uint32_t stride = (3u * static_cast<std::uint32_t>(w) + 3u) & ~3u;
    const std::uint32_t dataSize = stride * static_cast<std::uint32_t>(h);
    std::vector<char> pixels(dataSize);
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

// 构造演示用的多配色、多形状烟花配置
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
    cfg.origin = glm::vec3(-28.f + static_cast<float>(slot % 5) * 14.f, 0.f, -15.f + static_cast<float>((slot * 7) % 16));
    cfg.count = 700;
    cfg.speed = 19.f;
    cfg.height = 32.f + static_cast<float>((slot * 5) % 14);
    cfg.secondary = (slot % 2 == 0);
    return cfg;
}

// 离屏渲染并保存 3 张关键阶段截图（升空拖尾、多形状主爆、齐射与二次爆炸）
int runCapture(const std::filesystem::path& outputDir) {
    constexpr int w = 1280, h = 720;
    PreviewWindow win(w, h, false);
    DebugRenderer guidesRenderer;
    Guides guides{};
    guides.visible = true;
    guides.bounds = false;
    guides.axes = false;
    guides.heightLine = false;
    guides.launch = true;
    guides.water = true;
    guides.grid = true;

    Camera camera;
    camera.reset();

    ParticleSystem ps;
    RenderSettings rs{};
    rs.trails = true;
    rs.twinkle = true;

    const float dt = static_cast<float>(Timer::step);
    double simTime = 0.0;

    std::filesystem::create_directories(outputDir);
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.01f, 0.015f, 0.035f, 1.f);

    auto renderAndSave = [&](const char* name) {
        const View view = camera.view(static_cast<float>(w) / static_cast<float>(h));
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // DebugRenderer 的全屏天空/网格在 NDC z=0 处绘制，需关闭深度写入以免遮挡远景烟花
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        guidesRenderer.draw(view, guides);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);

        // 校验 draw 不改动粒子计数且无 OpenGL 错误
        const std::size_t countBefore = ps.particleCount();
        ps.draw(view);
        if (ps.particleCount() != countBefore) {
            throw std::runtime_error("ParticleSystem::draw mutated particleCount");
        }
        if (glGetError() != GL_NO_ERROR) {
            throw std::runtime_error("OpenGL error during particle draw");
        }

        // 读回像素确认画面中确实渲染出了高亮烟花粒子
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        int brightPixels = 0;
        for (std::size_t i = 0; i < px.size(); i += 4) {
            if (px[i] > 180 || px[i + 1] > 180 || px[i + 2] > 180) ++brightPixels;
        }
        if (brightPixels < 50) {
            throw std::runtime_error(std::string("Rendered frame too dark: ") + name);
        }
        saveBmp(outputDir / name, w, h);
    };

    // 截图 1：五枚礼花弹同步升空与尾迹
    for (int i = 0; i < 5; ++i) {
        ps.launch(makeShowcaseConfig(i), simTime);
    }
    for (int step = 0; step < 170; ++step) {
        simTime += dt;
        ps.update(dt, simTime, rs);
    }
    renderAndSave("01-ascent-trails.bmp");

    // 截图 2：多形状主爆炸绽放
    for (int step = 0; step < 210; ++step) {
        simTime += dt;
        ps.update(dt, simTime, rs);
    }
    renderAndSave("02-multi-burst.bmp");

    // 截图 3：多烟花齐射 + 二次子爆 + 飘落余烬
    for (int i = 0; i < 5; ++i) {
        FireworkConfig cfg = makeShowcaseConfig(i + 1);
        cfg.origin.x = -32.f + 16.f * static_cast<float>(i);
        cfg.height = 30.f + 5.f * static_cast<float>(i % 3);
        ps.launch(cfg, simTime);
    }
    for (int step = 0; step < 360; ++step) {
        simTime += dt;
        ps.update(dt, simTime, rs);
    }
    renderAndSave("03-salvo-secondary.bmp");

    std::cout << "[PASS] Captured 3 particle system screenshots.\n";
    return 0;
}

// 交互式预览窗口：支持自由摄像机、手动发射、齐射、切换形状与拖尾开关
int runPreview() {
    PreviewWindow win(scene::width, scene::height, true);
    glfwSwapInterval(1);

    DebugRenderer guidesRenderer;
    Guides guides{};
    guides.visible = true;
    guides.bounds = false;
    guides.axes = false;
    guides.heightLine = false;

    Camera camera;
    camera.reset();
    camera.setMode(CameraMode::Free);
    glfwSetWindowUserPointer(win.handle, &camera);
    glfwSetScrollCallback(win.handle, [](GLFWwindow* w, double, double dy) {
        static_cast<Camera*>(glfwGetWindowUserPointer(w))->zoom(static_cast<float>(dy));
    });

    ParticleSystem ps;
    RenderSettings rs{};
    rs.trails = true;
    rs.twinkle = true;
    Timer timer;

    // 启动时自动齐射 3 朵开场烟花
    for (int i = 0; i < 3; ++i) ps.launch(makeShowcaseConfig(i), 0.0);

    bool autoLaunch = true;
    double nextAuto = 1.4;
    int counter = 3;
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(win.handle, &mx, &my);

    // 边沿触发检测，避免长按按键在每帧重复触发发射
    std::array<bool, 512> prevKey{};
    auto keyPressed = [&](int k) {
        bool down = glfwGetKey(win.handle, k) == GLFW_PRESS;
        bool edge = down && !prevKey[static_cast<std::size_t>(k)];
        prevKey[static_cast<std::size_t>(k)] = down;
        return edge;
    };

    std::cout << "Controls: [Space] Launch  [1-5] Shapes  [B] Salvo  [G] Auto  [T] Trails  [R] Reset  [WASD+RMB] Camera  [Esc] Quit\n";
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.01f, 0.015f, 0.035f, 1.f);

    while (!glfwWindowShouldClose(win.handle)) {
        glfwPollEvents();
        if (keyPressed(GLFW_KEY_ESCAPE)) break;
        if (keyPressed(GLFW_KEY_SPACE)) ps.launch(makeShowcaseConfig(counter++), timer.time());
        if (keyPressed(GLFW_KEY_B)) {
            for (int i = 0; i < 5; ++i) ps.launch(makeShowcaseConfig(counter++), timer.time());
        }
        if (keyPressed(GLFW_KEY_G)) autoLaunch = !autoLaunch;
        if (keyPressed(GLFW_KEY_T)) rs.trails = !rs.trails;
        if (keyPressed(GLFW_KEY_F2)) guides.visible = !guides.visible;
        if (keyPressed(GLFW_KEY_R)) {
            ps.reset();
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

        const float elapsed = timer.tick();
        const float dt = std::min(0.1f, elapsed);

        // 右键拖拽旋转视角，WASD/QE 移动相机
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

        // 使用框架统一的固定步长（1/120 秒）推进物理模拟
        const int steps = timer.advance(elapsed);
        const double stepDt = Timer::step;
        double simTime = timer.time() - static_cast<double>(steps) * stepDt;
        for (int s = 0; s < steps; ++s) {
            simTime += stepDt;
            if (autoLaunch && simTime >= nextAuto) {
                ps.launch(makeShowcaseConfig(counter++), simTime);
                nextAuto = simTime + 1.1;
            }
            (void)ps.update(static_cast<float>(stepDt), simTime, rs);
        }

        const View view = camera.view(static_cast<float>(fbW) / static_cast<float>(fbH));
        glViewport(0, 0, fbW, fbH);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        guidesRenderer.draw(view, guides);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
        ps.draw(view);
        glfwSwapBuffers(win.handle);
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    try {
        namespace fs = std::filesystem;
        // 切换工作目录前先解析截图输出路径，避免相对路径错位
        const fs::path captureDir = (argc == 3 && std::string_view(argv[1]) == "--capture")
            ? fs::absolute(fs::path(argv[2])) : fs::path{};
        // 若当前目录找不到粒子着色器，自动切换到可执行文件目录（兼容 Windows 中文路径）
        if (!fs::exists("shaders/particle/particle.vert")) {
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
