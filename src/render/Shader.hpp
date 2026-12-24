#pragma once

#include "render/GLApi.hpp"
#include <glm/glm.hpp>
#include <string>
#include <unordered_map>

namespace apex {

class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    bool compile(const std::string& vertexSrc, const std::string& fragmentSrc, const std::string& debugName = "");
    void use() const;
    void destroy();
    bool isValid() const { return m_program != 0; }
    GLuint id() const { return m_program; }

    void setInt(const char* name, int value) const;
    void setFloat(const char* name, float value) const;
    void setVec2(const char* name, const glm::vec2& v) const;
    void setVec3(const char* name, const glm::vec3& v) const;
    void setVec4(const char* name, const glm::vec4& v) const;
    void setMat4(const char* name, const glm::mat4& m) const;

private:
    GLint getLocation(const char* name) const;
    GLuint m_program = 0;
    mutable std::unordered_map<std::string, GLint> m_cache;
};

} // namespace apex
