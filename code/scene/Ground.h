#pragma once
#include "SceneMesh.h"
#include "core/Shader.h"

namespace fw::scene {
class Ground {
public:
    Ground();
    void draw(const View& view, const Lights& lights) const;

private:
    Shader shader_;
    Mesh terrain_;
};
} // namespace fw::scene
