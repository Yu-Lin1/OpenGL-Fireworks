#pragma once
#include "SceneMesh.h"
#include "core/Shader.h"

namespace fw::scene {
class Skybox {
public:
    Skybox();
    void draw(const View& view) const;

private:
    Shader shader_;
    Mesh triangle_;
};
} // namespace fw::scene
