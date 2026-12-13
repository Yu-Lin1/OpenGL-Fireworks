#pragma once
#include "Camera.h"
#include "DebugRenderer.h"
#include "Timer.h"
#include <array>
#include <string>
namespace fw {
struct DebugStats {
    std::size_t particles=0, fireworks=0;
};
class DebugPanel {
    std::array<float,120> history_{};
    int cursor_=0, fontPixels_=0;
    float scale_=1, density_=1;
public:
    bool visible=true, vsync=true;
    std::string reloadStatus;
    void resize(int width,int height,float density);
    void draw(Camera&,Timer&,Guides&,int width,int height,DebugStats stats={});
    void labels(const View&,const Guides&) const;
};
}
