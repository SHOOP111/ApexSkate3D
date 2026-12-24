#include "render/Shader.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>

namespace apex {

Shader::~Shader() {
    destroy();
}

void Shader::destroy() {
    if (m_program != 0) {
        if (gl::DeleteProgram) {
            gl::DeleteProgram(m_program);
        }
        m_program = 0;
        m_cache.clear();
    }
}

static GLuint compileStage(GLenum type, const std::string& src, const std::string& debugName) {
    GLuint s = gl::CreateShader(type);
    const char* cstr = src.c_str();
    gl::ShaderSource(s, 1, &cstr, nullptr);
    gl::CompileShader(s);
    GLint ok = 0;
    gl::GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        gl::GetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(static_cast<size_t>(std::max(len, 1)));
        gl::GetShaderInfoLog(s, len, nullptr, log.data());
        std::cerr << "[Shader] Compile error in " << debugName
                  << (type == GL_VERTEX_SHADER ? " (VS): " : " (FS): ") << log.data() << "\n";
        gl::DeleteShader(s);
        return 0;
    }
    return s;
}

bool Shader::compile(const std::string& vertexSrc, const std::string& fragmentSrc, const std::string& debugName) {
    destroy();
    GLuint vs = compileStage(GL_VERTEX_SHADER, vertexSrc, debugName);
    if (!vs) return false;
    GLuint fs = compileStage(GL_FRAGMENT_SHADER, fragmentSrc, debugName);
    if (!fs) {
        gl::DeleteShader(vs);
        return false;
    }

    GLuint prog = gl::CreateProgram();
    gl::AttachShader(prog, vs);
    gl::AttachShader(prog, fs);
    gl::LinkProgram(prog);
    gl::DeleteShader(vs);
    gl::DeleteShader(fs);

    GLint ok = 0;
    gl::GetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        gl::GetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(static_cast<size_t>(std::max(len, 1)));
        gl::GetProgramInfoLog(prog, len, nullptr, log.data());
        std::cerr << "[Shader] Link error in " << debugName << ": " << log.data() << "\n";
        gl::DeleteProgram(prog);
        return false;
    }

    m_program = prog;
    return true;
}

void Shader::use() const {
    gl::UseProgram(m_program);
}

GLint Shader::getLocation(const char* name) const {
    std::string_view key(name);
    auto it = m_cache.find(key);
    if (it != m_cache.end()) return it->second;
    GLint loc = gl::GetUniformLocation(m_program, name);
    m_cache.emplace(std::string(key), loc);
    return loc;
}

void Shader::setInt(const char* name, int value) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform1i(loc, value);
}

void Shader::setFloat(const char* name, float value) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform1f(loc, value);
}

void Shader::setVec2(const char* name, const glm::vec2& v) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform2f(loc, v.x, v.y);
}

void Shader::setVec3(const char* name, const glm::vec3& v) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform3f(loc, v.x, v.y, v.z);
}

void Shader::setVec4(const char* name, const glm::vec4& v) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform4f(loc, v.x, v.y, v.z, v.w);
}

void Shader::setVec4Array(const char* name, int count, const glm::vec4* data) const {
    if (count <= 0 || !data) return;
    GLint loc = getLocation(name);
    if (loc >= 0) gl::Uniform4fv(loc, count, glm::value_ptr(data[0]));
}

void Shader::setMat3(const char* name, const glm::mat3& m) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::UniformMatrix3fv(loc, 1, GL_FALSE, glm::value_ptr(m));
}

void Shader::setMat4(const char* name, const glm::mat4& m) const {
    GLint loc = getLocation(name);
    if (loc >= 0) gl::UniformMatrix4fv(loc, 1, GL_FALSE, glm::value_ptr(m));
}

void Shader::setMat4Array(const char* name, int count, const glm::mat4* data) const {
    if (count <= 0 || !data) return;
    GLint loc = getLocation(name);
    if (loc >= 0) gl::UniformMatrix4fv(loc, count, GL_FALSE, glm::value_ptr(data[0]));
}

} // namespace apex
