#include "Shader.h"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <fstream>
#include <unordered_map>
#include <sstream>
#include <stdexcept>

namespace fw {
struct Shader::Impl {
    GLuint program = 0;
    std::unordered_map<std::string,GLint> locations;
    GLint location(const char* key) {
        auto [it, added]=locations.try_emplace(key,-1);
        if (added) it->second=glGetUniformLocation(program,key);
        return it->second;
    }
    ~Impl() { if (program) glDeleteProgram(program); }
};
Shader::Shader() : impl_(std::make_unique<Impl>()) {}
Shader::~Shader() = default;
static void attach(GLuint program, GLenum stage, const char* path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error(path);
    std::ostringstream buffer;
    buffer << file.rdbuf();
    auto source = buffer.str();
    const char* text = source.c_str();
    GLuint shader = glCreateShader(stage);
    glShaderSource(shader,1,&text,nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048]{};
        glGetShaderInfoLog(shader,sizeof log,nullptr,log);
        glDeleteShader(shader);
        throw std::runtime_error(std::string(path)+" "+log);
    }
    glAttachShader(program,shader);
    glDeleteShader(shader);
}
void Shader::load(const char* vertex, const char* fragment) {
    auto next = std::make_unique<Impl>();
    GLuint p = next->program = glCreateProgram();
    attach(p,GL_VERTEX_SHADER,vertex);
    attach(p,GL_FRAGMENT_SHADER,fragment);
    glLinkProgram(p);
    GLint ok;
    glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if (!ok) {
        char log[2048]{};
        glGetProgramInfoLog(p,sizeof log,nullptr,log);
        throw std::runtime_error(log);
    }
    impl_.swap(next);
}
unsigned Shader::id() const { return impl_->program; }
void Shader::bind() const { glUseProgram(id()); }
void Shader::set(const char* key, const glm::mat4& v) const {
    glUniformMatrix4fv(impl_->location(key),1,GL_FALSE,glm::value_ptr(v));
}
void Shader::set(const char* key, const glm::vec3& v) const {
    glUniform3fv(impl_->location(key),1,glm::value_ptr(v));
}
void Shader::set(const char* key, float v) const { glUniform1f(impl_->location(key),v); }
}
