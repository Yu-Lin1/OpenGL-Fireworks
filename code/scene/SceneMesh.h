#pragma once
#include <glm/glm.hpp>
#include <vector>

namespace fw::scene {
struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
    float material;
};

class Mesh {
public:
    Mesh();
    ~Mesh();
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    void upload(const std::vector<Vertex>& vertices);
    void draw(int count = 0) const;

private:
    unsigned int vao_ = 0, buffer_ = 0;
    int count_ = 0;
};
} // namespace fw::scene
