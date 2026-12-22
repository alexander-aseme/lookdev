#pragma once
#include <string>

#include <glm/glm.hpp>

#include "render/gl.h"

namespace render {

// A vertex + fragment program loaded from two files. The files have no
// #version line; the right one for desktop GL or WebGL 2 is prepended.
class Shader {
public:
    bool load(const std::string& vertPath, const std::string& fragPath);
    void destroy();
    bool valid() const { return program_ != 0; }
    void use() const { glUseProgram(program_); }

    void set(const char* name, int v) const;
    void set(const char* name, float v) const;
    void set(const char* name, const glm::vec2& v) const;
    void set(const char* name, const glm::vec3& v) const;
    void set(const char* name, const glm::vec4& v) const;
    void set(const char* name, const glm::mat3& m) const;
    void set(const char* name, const glm::mat4& m) const;

    const std::string& error() const { return error_; }

private:
    GLint loc(const char* name) const { return glGetUniformLocation(program_, name); }
    GLuint program_ = 0;
    std::string error_;
};

}  // namespace render
