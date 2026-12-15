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

    // Verify pollInput safely handles null window and Audio handles events cleanly.
    const Commands nullCmd = pollInput(nullptr, false, false);
    if (nullCmd.launch || nullCmd.reset || nullCmd.toggleFullscreen || nullCmd.quit) return 5;

    Audio audio;
    AudioSettings audioCfg;
    audioCfg.sound = true;
    audioCfg.music = false;
    audioCfg.muted = true;
    audioCfg.volume = 0.5f;
    audio.configure(audioCfg, false);
    LaunchEvent launchEvt;
    launchEvt.position = glm::vec3(0.f, 0.f, 0.f);
    launchEvt.type = FireworkType::Heart;
    audio.onLaunch(launchEvt);
    ExplosionEvent expEvt;
    expEvt.position = glm::vec3(0.f, 40.f, 0.f);
    expEvt.type = FireworkType::Heart;
    expEvt.secondary = false;
    audio.onExplosion(expEvt);
    audio.reset();

    GUI gui;
    if (gui.capturesMouse() || gui.capturesKeyboard()) return 6;
    return 0;
}
