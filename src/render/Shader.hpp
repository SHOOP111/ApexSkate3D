#pragma once

#include "render/GLApi.hpp"
#include <glm/glm.hpp>
#include <string>
#include <string_view>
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
    void setVec4Array(const char* name, int count, const glm::vec4* data) const;
    void setMat3(const char* name, const glm::mat3& m) const;
    void setMat4(const char* name, const glm::mat4& m) const;
    void setMat4Array(const char* name, int count, const glm::mat4* data) const;

private:
    struct TransparentHash {
        using is_transparent = void;
        size_t operator()(std::string_view sv) const noexcept {
            return std::hash<std::string_view>{}(sv);
        }
    };
    struct TransparentEqual {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const noexcept {
            return a == b;
        }
    };

    GLint getLocation(const char* name) const;
    GLuint m_program = 0;
    mutable std::unordered_map<std::string, GLint, TransparentHash, TransparentEqual> m_cache;
};

} // namespace apex
