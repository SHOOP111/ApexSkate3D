#pragma once

#include "render/GLApi.hpp"
#include "render/Shader.hpp"
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

namespace apex {

struct Particle {
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec4 color{1.0f};       // HDR RGB (>1 for bloom!) + alpha
    float size = 0.1f;
    float life = 0.0f;
    float maxLife = 1.0f;
    float gravity = 9.8f;
    float drag = 0.5f;
    float floorY = 0.02f;
    bool additive = true;
};

class ParticleSystem {
public:
    ParticleSystem() = default;
    ~ParticleSystem();

    bool init(size_t maxParticles = 4096);
    void destroy();

    void update(float dt);
    void render(const glm::mat4& view, const glm::mat4& proj);

    void emitGrindSparks(const glm::vec3& pos, const glm::vec3& vel, int count = 8);
    void emitPowerslideSmoke(const glm::vec3& pos, const glm::vec3& vel, int count = 4);
    void emitLandingDust(const glm::vec3& pos, float impactSpeed, int count = 18);
    void emitTrickBurst(const glm::vec3& pos, const glm::vec3& hdrColor, int count = 32);
    void emitAmbientMotes(const glm::vec3& centerPos, float radius = 25.0f, int count = 2);

    size_t activeCount() const { return m_particles.size(); }

private:
    struct GpuParticle {
        glm::vec4 posSize; // xyz = pos, w = size
        glm::vec4 color;   // rgba (HDR)
    };

    void spawn(const Particle& p);
    float randRange(float lo, float hi);

    std::vector<Particle> m_particles;
    std::vector<GpuParticle> m_gpuBuffer;
    size_t m_maxParticles = 4096;
    uint32_t m_rngState = 0x517cc1b7u;

    GLuint m_vao = 0;
    GLuint m_quadVbo = 0;
    GLuint m_instanceVbo = 0;
    Shader m_shader;
};

} // namespace apex
