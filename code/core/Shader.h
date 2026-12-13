#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class Shader {
public:
    Shader();
    ~Shader();
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    void load(const char* vertexPath, const char* fragmentPath);
    void swap(Shader& other) noexcept { impl_.swap(other.impl_); }
    void bind() const;
    void set(const char* name, const glm::mat4& value) const;
    void set(const char* name, const glm::vec3& value) const;
    void set(const char* name, float value) const;
    unsigned int id() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
