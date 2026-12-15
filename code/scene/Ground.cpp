#include "Ground.h"
#include "LakeGeometry.h"
#include "Lighting.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace fw::scene {
namespace {
void triangle(std::vector<Vertex>& vertices, glm::vec3 a, glm::vec3 b, glm::vec3 c,
              float material, bool faceUp = false) {
    auto normal = glm::normalize(glm::cross(b - a, c - a));
    if (faceUp && normal.y < 0.f) {
        std::swap(b, c);
        normal = -normal;
    }
    for (auto point : {a, b, c}) vertices.push_back({point, normal, material});
}

void quad(std::vector<Vertex>& vertices, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d) {
    triangle(vertices, a, b, c, 0.f, true);
    triangle(vertices, a, c, d, 0.f, true);
}

float terrainHeight(float x, float z, float distance) {
    const float slope = 1.f - std::exp(-distance * .085f);
    const float hills = 2.2f + 1.3f * std::sin(z * .071f + x * .093f) +
                        1.1f * std::cos(z * .156f - x * .048f);
    const float mountains = std::clamp((distance - 14.f) / 60.f, 0.f, 1.f) *
        (12.f + 12.f * std::sin(x * .038f + z * .017f) * std::sin(x * .038f + z * .017f) +
         8.f * std::cos(z * .08f + x * .022f));
    return lake - .32f + slope * (std::max(.95f,hills) + mountains);
}

constexpr float fullTurn = 6.2831853f;

glm::vec3 radial(float angle, float radius, float y) {
    return {std::cos(angle) * radius, y, std::sin(angle) * radius};
}

void pine(std::vector<Vertex>& vertices, glm::vec3 base, float height, float shape, float phase) {
    constexpr int sides = 8;
    const int layers = 4 + static_cast<int>(shape * 3.f);
    const float crownWidth = height * (.16f + .105f * shape);
    const glm::vec3 lean = radial(phase, height * (.018f + .045f * shape), 0.f);

    for (int side = 0; side < sides; ++side) {
        const float a = phase + fullTurn * side / sides;
        const float b = a + fullTurn / sides;
        const auto lowA = base + radial(a,.034f*height,0.f);
        const auto lowB = base + radial(b,.034f*height,0.f);
        const auto highA = base + radial(a,.020f*height,.60f*height) + lean*.60f;
        const auto highB = base + radial(b,.020f*height,.60f*height) + lean*.60f;
        triangle(vertices,lowA,highA,highB,2.f);
        triangle(vertices,lowA,highB,lowB,2.f);
    }

    for (int layer = 0; layer < layers; ++layer) {
        const float t = layer / float(layers-1);
        const float baseHeight = height * (.18f + .57f*t + .09f*shape);
        const float radius = crownWidth * (1.f-.79f*t) * (1.f+.09f*std::sin(phase+layer*2.6f));
        const auto center = base + lean * t;
        const auto top = center + glm::vec3(0.f,baseHeight+height*(.28f-.11f*t),0.f);
        const auto underside = center + glm::vec3(0.f,baseHeight+.055f*height,0.f);
        auto tip = [&](int index) {
            const float angle = phase + layer*.41f + fullTurn*(index%sides)/sides;
            const float irregular = std::sin(angle*3.f + phase*1.7f);
            const float branch = index%2 ? .76f : 1.f;
            return center + radial(angle,radius*branch*(1.f+.15f*irregular),
                                    baseHeight + height*.052f*irregular);
        };
        for (int side = 0; side < sides; ++side) {
            triangle(vertices,tip(side),top,tip(side+1),1.f);
            triangle(vertices,tip(side),tip(side+1),underside,1.f);
        }
    }
}

void boulder(std::vector<Vertex>& vertices, glm::vec3 base, float size, float phase) {
    constexpr int sides = 7;
    const auto crown = base + radial(phase+.4f,.26f*size,.59f*size);
    auto rim = [&](int index) {
        const float angle = phase + fullTurn * (index%sides) / sides;
        return base + radial(angle,size*(.74f+.22f*std::sin(4.f*angle)),size*.10f*std::cos(3.f*angle));
    };
    for (int side=0; side<sides; ++side)
        triangle(vertices,rim(side),crown,rim(side+1),3.f);
}

std::vector<Vertex> makeTerrain() {
    std::vector<Vertex> vertices;
    constexpr int bankSteps = shoreSegments, depthSteps = 36;
    for (float side : {-1.f, 1.f}) {
        auto point = [side](int depth, int along) {
            const float z = farShore + (nearShore - farShore) * along / bankSteps;
            const float distance = 180.f * std::pow(depth / float(depthSteps), 1.65f);
            const float x = bankX(z, side) + side * distance;
            return glm::vec3(x, terrainHeight(x, z, distance), z);
        };
        for (int z = 0; z < bankSteps; ++z)
            for (int d = 0; d < depthSteps; ++d)
                quad(vertices, point(d,z), point(d,z+1), point(d+1,z+1), point(d+1,z));
    }
    for (float end : {farShore, nearShore}) {
        const float direction = end == farShore ? -1.f : 1.f;
        auto point = [end,direction](int depth, int across) {
            const float distance = 220.f * std::pow(depth / float(depthSteps), 1.5f);
            const float left = bankX(end, -1.f);
            const float right = bankX(end, 1.f);
            const float x = left + (right - left) * across / bankSteps;
            const float z = end + direction * distance;
            return glm::vec3(x, terrainHeight(x, z, distance), z);
        };
        for (int x = 0; x < bankSteps; ++x)
            for (int d = 0; d < depthSteps; ++d)
                quad(vertices, point(d,x), point(d,x+1), point(d+1,x+1), point(d+1,x));
        for (float side : {-1.f, 1.f}) {
            auto corner = [end,direction,side](int across, int depth) {
                const float lateral = 180.f * std::pow(across / float(depthSteps), 1.65f);
                const float longitudinal = 220.f * std::pow(depth / float(depthSteps), 1.5f);
                const float x = bankX(end,side) + side * lateral;
                const float z = end + direction * longitudinal;
                const float distance = std::hypot(lateral,longitudinal);
                return glm::vec3(x,terrainHeight(x,z,distance),z);
            };
            for (int x = 0; x < depthSteps; ++x)
                for (int d = 0; d < depthSteps; ++d)
                    quad(vertices, corner(x,d), corner(x+1,d), corner(x+1,d+1), corner(x,d+1));
        }
    }

    std::mt19937 rng(217);
    std::uniform_real_distribution<float> unit(0.f, 1.f);
    for (int i = 0; i < 790; ++i) {
        const float side = i % 2 ? 1.f : -1.f;
        const bool atFarEnd = i >= 610;
        const float along = -123.f + 270.f*unit(rng);
        const float grove = .5f + .5f*std::sin(along*.115f + side*1.9f);
        const float d = 4.f + (atFarEnd ? 42.f : 65.f) * unit(rng);
        if (!atFarEnd && unit(rng) > .35f+.65f*grove) continue;
        const float z = atFarEnd ? farShore - d : along;
        const float x = atFarEnd ? -100.f + 200.f*unit(rng) : bankX(z,side) + side*d;
        const float scale = unit(rng);
        pine(vertices,{x,terrainHeight(x,z,d)-.34f,z},2.3f+10.4f*scale*scale,
             unit(rng),fullTurn*unit(rng));
    }
    for (int i = 0; i < 330; ++i) {
        const float side = i % 2 ? 1.f : -1.f;
        const float z = -120.f + 268.f*unit(rng);
        const float d = .65f + 16.f*unit(rng);
        const float x = bankX(z,side) + side*d;
        const float size = .28f + 2.3f*std::pow(unit(rng),3.f);
        boulder(vertices,{x,terrainHeight(x,z,d)-.21f*size,z},size,unit(rng)*fullTurn);
    }
    return vertices;
}
} // namespace

Ground::Ground() {
    shader_.load("shaders/scene/ground.vert", "shaders/scene/ground.frag");
    terrain_.upload(makeTerrain());
}

void Ground::draw(const View& view, const Lights& lights) const {
    shader_.bind();
    shader_.set("viewProjection", view.projection * view.view);
    shader_.set("eye", view.eye);
    bindSceneLights(shader_, lights);
    terrain_.draw();
}
} // namespace fw::scene
