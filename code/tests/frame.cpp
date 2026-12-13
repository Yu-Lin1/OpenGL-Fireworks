#include "Fireworks.h"

// 仅用于编译检查。调用前已处理窗口事件、摄像机和帧缓冲尺寸。
namespace fw {
bool frame(float dt, float aspect, float& time, Controls& controls,
           Camera& camera, ParticleSystem& particles, Scene& scene, Water& water,
           PostProcessing& post, UIManager& ui, ShowController& show, AudioManager& audio) {
    const Commands cmd = ui.beginFrame(controls, particles.particleCount());
    if (cmd.quit) return false;
    if (cmd.reset) {
        time = 0.f;
        particles.reset();
        scene.reset();
        show.reset();
        audio.reset();
    }
    audio.configure(controls.sound, controls.music, controls.paused);
    if (!controls.paused && !cmd.reset) {
        time += dt;
        auto launch = [&](const FireworkConfig& cfg) {
            particles.launch(cfg);
            audio.onLaunch(cfg);
        };
        if (cmd.launch) launch(controls.firework);
        if (controls.automatic)
            for (const auto& cfg : show.update(dt, controls.firework)) launch(cfg);
        const auto events = particles.update(dt, controls.render);
        scene.update(dt, events);
        for (const auto& event : events) audio.onExplosion(event);
    }

    auto drawWorld = [&](const View& v) {
        scene.drawSkyAndGround(v);
        particles.draw(v);
    };
    ReflectionMap map{};
    if (controls.render.reflection) {
        const auto mirror = camera.mirroredView(aspect);
        post.beginReflection();
        drawWorld(mirror);
        map = post.endReflection(mirror);
    }
    const auto view = camera.view(aspect);
    post.beginHDR();
    scene.drawSkyAndGround(view);
    water.draw(view, scene.lights(), map, time, controls.render);
    particles.draw(view);
    post.present(controls.render);
    ui.draw();
    return true;
}
}
