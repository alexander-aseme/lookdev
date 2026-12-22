#include "render/shader.h"

#include <fstream>
#include <sstream>

#include <glm/gtc/type_ptr.hpp>

namespace render {
namespace {

bool readFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

GLuint compile(GLenum type, const std::string& body, const std::string& path, std::string& err) {
    std::string src = std::string(LOOKDEV_GLSL_HEADER) + "#line 1\n" + body;
    const char* p = src.c_str();
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof log, nullptr, log);
        err = path + ":\n" + log;
        glDeleteShader(s);
        return 0;
    }
    return s;
}

}  // namespace

bool Shader::load(const std::string& vertPath, const std::string& fragPath) {
    std::string vsrc, fsrc;
    if (!readFile(vertPath, vsrc)) { error_ = "Cannot read " + vertPath; return false; }
    if (!readFile(fragPath, fsrc)) { error_ = "Cannot read " + fragPath; return false; }

    GLuint vs = compile(GL_VERTEX_SHADER, vsrc, vertPath, error_);
    if (!vs) return false;
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsrc, fragPath, error_);
    if (!fs) { glDeleteShader(vs); return false; }

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    // Fixed attribute slots so every mesh VAO works with every shader.
    glBindAttribLocation(prog, 0, "aPosition");
    glBindAttribLocation(prog, 1, "aNormal");
    glBindAttribLocation(prog, 2, "aUV");
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetProgramInfoLog(prog, sizeof log, nullptr, log);
        error_ = std::string("Link failed:\n") + log;
        glDeleteProgram(prog);
        return false;
    }
    destroy();  // replace only once the new program works (keeps hot reload safe)
    program_ = prog;
    error_.clear();
    return true;
}

void Shader::destroy() {
    if (program_) glDeleteProgram(program_);
    program_ = 0;
}

void Shader::set(const char* n, int v) const { glUniform1i(loc(n), v); }
void Shader::set(const char* n, float v) const { glUniform1f(loc(n), v); }
void Shader::set(const char* n, const glm::vec2& v) const { glUniform2fv(loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::vec3& v) const { glUniform3fv(loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::vec4& v) const { glUniform4fv(loc(n), 1, glm::value_ptr(v)); }
void Shader::set(const char* n, const glm::mat3& m) const { glUniformMatrix3fv(loc(n), 1, GL_FALSE, glm::value_ptr(m)); }
void Shader::set(const char* n, const glm::mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, glm::value_ptr(m)); }

}  // namespace render
