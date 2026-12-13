#pragma once
#include "common/Types.h"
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
    void bind() const;
    unsigned int id() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
