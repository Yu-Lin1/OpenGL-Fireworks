#include "particle/ParticleSystem.h"
#include "particle/Firework.h"
#include "particle/ParticlePhysics.h"
#include "effects/FireworkShapes.h"
#include "effects/ParticleEffect.h"
#include "effects/SecondaryBurst.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace fw {

namespace {

// 轻量确定性伪随机数生成器（xorshift32），为每次爆炸派生种子并保证 reset 后可复现
struct FastRng {
    std::uint32_t state = 0x9E3779B9u;

    std::uint32_t nextU32() {
        std::uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x ? x : 0x9E3779B9u;
        return state;
    }

    float nextFloat(float lo, float hi) {
        const float u = static_cast<float>(nextU32() & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
        return lo + (hi - lo) * u;
    }
};

// 升空火箭喷射尾迹的时间间隔（约 75 Hz，保证升空火尾平滑且与帧率无关）
constexpr float kRocketTrailInterval = 1.f / 75.f;

} // namespace

struct ParticleSystem::Impl {
    // 升空中的礼花弹及其拖尾发射计时累加器
    struct ActiveRocket {
        Firework firework;
        float trailAccumulator = 0.f;
    };

    std::vector<ActiveRocket> rockets;          // 当前正在升空的礼花弹
    std::vector<Particle> particles;            // 存活的火花与拖尾紧凑数组（预分配池，swap-and-pop 回收）
    std::vector<Particle> newTrails;            // 传给成员三 applyEffects 的临时拖尾缓冲区，避免遍历中扩容
    std::vector<Particle> pendingSparks;        // 本步新产生的爆炸火花，遍历结束后统一并入主池
    mutable std::vector<Particle> renderBuffer; // 合并火箭与粒子用于单次批量绘制
    mutable detail::ParticleBatchRenderer renderer;
    FastRng rng;
    std::vector<WaterImpact> impacts;

    Impl() {
        // 预先分配合理容量，运行稳态下避免频繁堆内存重分配
        rockets.reserve(64);
        particles.reserve(16384);
        newTrails.reserve(4096);
        pendingSparks.reserve(4096);
        renderBuffer.reserve(16384);
    }

    ~Impl() {
        renderer.release();
    }

    // 在总粒子上限预算内合并新粒子；高优先级（主火花）超出预算时优先回收旧拖尾
    void appendWithBudget(std::vector<Particle>& source, bool highPriority) {
        if (source.empty()) return;

        const std::size_t budget =
            (rockets.size() < detail::kMaxParticles)
                ? (detail::kMaxParticles - rockets.size())
                : 0;

        if (particles.size() + source.size() <= budget) {
            particles.insert(particles.end(), source.begin(), source.end());
            source.clear();
            return;
        }

        if (highPriority && particles.size() + source.size() > budget) {
            // 优先腾出拖尾粒子的名额，保证大规模齐射时主烟花形态依然完整
            std::size_t need = (particles.size() + source.size()) - budget;
            std::size_t i = 0;
            while (i < particles.size() && need > 0) {
                if (particles[i].kind == ParticleKind::Trail) {
                    particles[i] = particles.back();
                    particles.pop_back();
                    --need;
                } else {
                    ++i;
                }
            }
        }

        const std::size_t room = (particles.size() < budget) ? (budget - particles.size()) : 0;
        const std::size_t count = std::min(room, source.size());
        if (count > 0) {
            particles.insert(particles.end(), source.begin(), source.begin() + static_cast<std::ptrdiff_t>(count));
        }
        source.clear();
    }

    // 为升空中的礼花弹按固定频率生成尾迹火星
    void emitRocketTrail(const Firework& fw, float dt, float& accumulator) {
        accumulator += dt;
        while (accumulator >= kRocketTrailInterval) {
            accumulator -= kRocketTrailInterval;
            Particle trail{};
            trail.kind = ParticleKind::Trail;
            trail.position = fw.rocket.position - glm::vec3(0.f, 0.25f, 0.f);
            trail.velocity = glm::vec3(
                rng.nextFloat(-1.1f, 1.1f),
                -rng.nextFloat(1.5f, 4.5f),
                rng.nextFloat(-1.1f, 1.1f));
            trail.acceleration = glm::vec3(0.f);
            trail.color = glm::mix(glm::vec3(1.f, 0.72f, 0.28f), fw.config.color, 0.25f);
            trail.age = 0.f;
            trail.lifetime = rng.nextFloat(0.28f, 0.52f);
            trail.size = rng.nextFloat(0.08f, 0.13f);
            trail.alpha = 0.9f;
            trail.brightness = 2.8f;
            trail.drag = 2.2f;
            trail.secondary = false;
            newTrails.push_back(trail);
        }
    }

        // 为新发射的礼花弹预留 1 个名额：未满直接放行；满额时优先回收 1 颗拖尾粒子
    bool tryMakeRoomForRocket() {
        while (rockets.size() + particles.size() >= detail::kMaxParticles) {
            bool reclaimedTrail = false;
            for (std::size_t i = 0; i < particles.size(); ++i) {
                if (particles[i].kind == ParticleKind::Trail) {
                    particles[i] = particles.back();
                    particles.pop_back();
                    reclaimedTrail = true;
                    break;
                }
            }
            if (!reclaimedTrail) {
                return false;
            }
        }
        return true;
    }
};

ParticleSystem::ParticleSystem() : impl_(std::make_unique<Impl>()) {}
ParticleSystem::~ParticleSystem() = default;

LaunchEvent ParticleSystem::launch(const FireworkConfig& config, double time) {
    if (!std::isfinite(time)) {
        throw std::invalid_argument("Launch time must be finite");
    }
    detail::validateConfig(config);

    if (!impl_->tryMakeRoomForRocket()) {
        // 已达全局粒子上限（65536）且无可回收的拖尾粒子：拒绝入队，返回 intensity=0 的事件供音效模块跳过
        LaunchEvent rejected{};
        rejected.position = config.origin;
        rejected.color = config.color;
        rejected.type = config.type;
        rejected.intensity = 0.f;
        rejected.radius = 0.f;
        rejected.time = time;
        return rejected;
    }

    Firework fw = detail::createFirework(config, time);
    LaunchEvent event = detail::makeLaunchEvent(fw);
    impl_->rockets.push_back({std::move(fw), 0.f});
    return event;
}

Explosions ParticleSystem::update(float dt, double time, const RenderSettings& settings) {
    if (!std::isfinite(dt) || dt < 0.f) {
        throw std::invalid_argument("ParticleSystem::update requires non-negative finite dt");
    }
    if (!std::isfinite(time)) {
        throw std::invalid_argument("ParticleSystem::update requires finite time");
    }

    impl_->impacts.clear();
    Explosions events;
    if (dt == 0.f) return events;

    impl_->newTrails.clear();
    impl_->pendingSparks.clear();

    // 第一阶段：更新所有升空中的礼花弹，到达顶点高度时触发主爆炸
    std::size_t rIdx = 0;
    while (rIdx < impl_->rockets.size()) {
        auto& active = impl_->rockets[rIdx];
        Firework& fw = active.firework;

        detail::integrateParticle(fw.rocket, dt);

        if (settings.trails) {
            impl_->emitRocketTrail(fw, dt, active.trailAccumulator);
        }

        // 竖直速度归零、抵达目标高度或到达兜底寿命时引爆
        const float targetY = fw.config.origin.y + fw.config.height;
        const bool reachedApex = fw.rocket.velocity.y <= 0.f ||
                                 fw.rocket.position.y >= targetY ||
                                 fw.rocket.age >= fw.rocket.lifetime;
        if (reachedApex) {
            glm::vec3 burstCenter = fw.rocket.position;
            burstCenter.y = std::max(burstCenter.y, scene::lake + 0.5f);

            const ExplosionEvent burstEvent = detail::makeExplosionEvent(fw, burstCenter, time);
            events.push_back(burstEvent);

            // 调用成员三的形态生成器产生主火花，并做基础字段兜底
            auto sparks = makePattern(fw.config, burstCenter, impl_->rng.nextU32());
            for (auto& s : sparks) {
                if (s.lifetime <= 0.f) s.lifetime = 1.5f;
                if (s.size <= 0.f) s.size = 0.12f;
                if (!fw.config.secondary) s.secondary = false;
                impl_->pendingSparks.push_back(s);
            }

            // 使用 swap-and-pop 以 O(1) 复杂度移除已爆炸火箭
            impl_->rockets[rIdx] = std::move(impl_->rockets.back());
            impl_->rockets.pop_back();
        } else {
            ++rIdx;
        }
    }

    // 第二阶段：积分所有存活火花与拖尾、更新外观/收集拖尾、处理二次爆炸并回收失效粒子
    std::size_t pIdx = 0;
    while (pIdx < impl_->particles.size()) {
        Particle& p = impl_->particles[pIdx];
        const auto previous = p.position;
        detail::integrateParticle(p, dt);
        if (p.kind == ParticleKind::Spark && previous.y >= scene::lake &&
            p.position.y < scene::lake) {
            const float fraction = (previous.y - scene::lake) / (previous.y - p.position.y);
            impl_->impacts.push_back({glm::mix(previous, p.position, fraction), p.color});
        }

        if (detail::isParticleExpired(p)) {
            // 仅水面上方寿命结束且带 secondary 标记的主火花可触发二次爆炸
            if (p.kind == ParticleKind::Spark && p.secondary && p.position.y >= scene::lake) {
                const ExplosionEvent secEvent = detail::makeSecondaryExplosionEvent(p, time);
                events.push_back(secEvent);

                auto children = secondaryBurst(secEvent, impl_->rng.nextU32());
                for (auto& child : children) {
                    // 严格遵守接口约定：清除二次火花的 secondary 标志，防止无限递归爆炸
                    child.secondary = false;
                    if (child.lifetime <= 0.f) child.lifetime = 1.f;
                    if (child.size <= 0.f) child.size = 0.09f;
                    impl_->pendingSparks.push_back(child);
                }
            }

            // O(1) 交换尾部元素并弹出，实现高效回收
            impl_->particles[pIdx] = impl_->particles.back();
            impl_->particles.pop_back();
            continue;
        }

        if (p.kind == ParticleKind::Spark) {
            // 先按寿命计算基础透明度，再交给成员三叠加闪烁/渐变色并生成拖尾
            p.alpha = detail::computeBaseAlpha(p);
            applyEffects(p, dt, settings, impl_->newTrails);
        } else if (p.kind == ParticleKind::Trail) {
            detail::updateTrailVisuals(p, dt);
        }

        ++pIdx;
    }

    // 第三阶段：遍历结束后统一并入新火花和拖尾，避免在迭代过程中扩容失效
    impl_->appendWithBudget(impl_->pendingSparks, /*highPriority=*/true);
    if (settings.trails) {
        impl_->appendWithBudget(impl_->newTrails, /*highPriority=*/false);
    } else {
        impl_->newTrails.clear();
    }

    return events;
}

void ParticleSystem::draw(const View& view) const {
    const std::size_t total = impl_->rockets.size() + impl_->particles.size();
    if (total == 0) return;

    // 合并火箭与所有粒子为单个批次渲染；draw 不修改任何物理状态也不推进时间
    impl_->renderBuffer.clear();
    impl_->renderBuffer.reserve(total);
    for (const auto& active : impl_->rockets) {
        impl_->renderBuffer.push_back(active.firework.rocket);
    }
    impl_->renderBuffer.insert(impl_->renderBuffer.end(),
                               impl_->particles.begin(), impl_->particles.end());

    impl_->renderer.draw(view, impl_->renderBuffer);
}

std::size_t ParticleSystem::particleCount() const {
    return impl_->rockets.size() + impl_->particles.size();
}

const std::vector<WaterImpact>& ParticleSystem::waterImpacts() const {
    return impl_->impacts;
}

void ParticleSystem::reset() {
    impl_->impacts.clear();
    impl_->rockets.clear();
    impl_->particles.clear();
    impl_->newTrails.clear();
    impl_->pendingSparks.clear();
    impl_->renderBuffer.clear();
    impl_->rng = FastRng{};
}

} // namespace fw
