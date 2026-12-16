#include "Fireworks.h"
#include <type_traits>
using namespace fw;

int main() {
    FireworkShow show;
    show.load("assets/shows/classic.json");
    if (show.update(0).size() != 1 || !show.update(.5f).empty() || show.update(2).size() != 2) return 1;
    show.reset();
    if (show.update(0).size() != 1) return 2;
    show.load("assets/shows/romantic.json");
    if (show.update(0).at(0).type != FireworkType::Heart) return 3;
    show.load("assets/shows/finale.json");
    if (show.update(0).size() != 3 || !show.update(1).empty()) return 4;

    // Verify pollInput safely handles null window.
    const Commands nullCmd = pollInput(nullptr, false, false);
    if (nullCmd.launch || nullCmd.reset || nullCmd.toggleFullscreen || nullCmd.quit) return 5;

    Audio audio;
    AudioSettings audioCfg;
    audioCfg.sound = true;
    audioCfg.music = false;
    audioCfg.muted = false;
    audioCfg.volume = 0.0f; // Keep output silent during automated test while enabling audio gating.
    audio.configure(audioCfg, false);

    // Rejected launch/explosion (intensity <= 0 per PR #10 cap convention) must be skipped.
    LaunchEvent rejectedLaunch;
    rejectedLaunch.position = glm::vec3(0.f, 0.f, 0.f);
    rejectedLaunch.type = FireworkType::Heart;
    rejectedLaunch.intensity = 0.0f;
    rejectedLaunch.radius = 0.0f;
    audio.onLaunch(rejectedLaunch);
    if (audio.acceptedCount() != 0) return 6;

    ExplosionEvent rejectedExplosion;
    rejectedExplosion.position = glm::vec3(0.f, 40.f, 0.f);
    rejectedExplosion.type = FireworkType::Heart;
    rejectedExplosion.intensity = 0.0f;
    audio.onExplosion(rejectedExplosion);
    if (audio.acceptedCount() != 0) return 7;

    // Valid launch and explosion events must be accepted, then cleared on reset.
    LaunchEvent validLaunch;
    validLaunch.position = glm::vec3(0.f, 0.f, 0.f);
    validLaunch.type = FireworkType::Heart;
    validLaunch.intensity = 1.0f;
    audio.onLaunch(validLaunch);
    if (audio.acceptedCount() != 1) return 8;

    ExplosionEvent validExplosion;
    validExplosion.position = glm::vec3(0.f, 40.f, 0.f);
    validExplosion.type = FireworkType::Heart;
    validExplosion.secondary = false;
    validExplosion.intensity = 1.0f;
    audio.onExplosion(validExplosion);
    if (audio.acceptedCount() != 2) return 9;

    audio.configure(audioCfg, true);
    audio.configure(audioCfg, true);
    audio.onLaunch(validLaunch);
    audio.onExplosion(validExplosion);
    if (audio.acceptedCount() != 2) return 10;

    audio.configure(audioCfg, false);
    if (audio.acceptedCount() != 2) return 11;
    audio.onExplosion(validExplosion);
    if (audio.acceptedCount() != 3) return 12;

    audio.configure(audioCfg, true);
    audio.reset();
    audio.configure(audioCfg, false);
    if (audio.acceptedCount() != 0) return 13;

    GUI gui;
    if (gui.capturesMouse() || gui.capturesKeyboard()) return 14;
    return 0;
}
