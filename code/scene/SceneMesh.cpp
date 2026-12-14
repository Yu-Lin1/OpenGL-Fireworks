#include "SceneMesh.h"
#include <glad/gl.h>
#include <cstddef>

namespace fw::scene {
namespace {
void attribute(GLuint index, GLint size, std::size_t offset) {
    glEnableVertexAttribArray(index);
    glVertexAttribPointer(index, size, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<const void*>(offset));
}
}

Mesh::Mesh() { glGenVertexArrays(1, &vao_); }

Mesh::~Mesh() {
    glDeleteBuffers(1, &buffer_);
    glDeleteVertexArrays(1, &vao_);
}

void Mesh::upload(const std::vector<Vertex>& vertices) {
    count_ = static_cast<GLsizei>(vertices.size());
    glGenBuffers(1, &buffer_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, buffer_);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
    attribute(0, 3, offsetof(Vertex, position));
    attribute(1, 3, offsetof(Vertex, normal));
    attribute(2, 1, offsetof(Vertex, material));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Mesh::draw(int count) const {
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, count ? count : count_);
    glBindVertexArray(0);
}
} // namespace fw::scene
