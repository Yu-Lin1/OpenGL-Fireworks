#pragma once
#include "SceneConfig.h"
#include "Shader.h"
namespace fw {
struct Guides {
    bool visible=true, grid=true, water=true, axes=true, launch=true, bounds=true, heightLine=true;
    float altitude=scene::burstHeight, radius=scene::burstRadius;
};
class DebugRenderer {
    Shader grid_,lines_;
    unsigned vao_=0, buffer_=0;
public:
    DebugRenderer();
    ~DebugRenderer();
    void reload();
    void draw(const View& view,const Guides& guides);
};
}
