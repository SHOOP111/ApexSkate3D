#include "render/ParticleSystem.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

static const char* kParticleVS = R"GLSL(
#version 410 core
layout(location = 0) in vec2 aQuad;
layout(location = 1) in vec4 aPosSize;
layout(location = 2) in vec4 aColor;

uniform mat4 uView;
uniform mat4 uProj;

out vec2 vUV;
out vec4 vColor;

void main() {
    vec3 camRight = vec3(uView[0][0], uView[1][0], uView[2][0]);
    vec3 camUp    = vec3(uView[0][1], uView[1][1], uView[2][1]);
    vec3 worldPos = aPosSize.xyz + (camRight * aQuad.x + camUp * aQuad.y) * aPosSize.w;
    vUV = aQuad * 0.5 + 0.5;
    vColor = aColor;
    gl_Position = uProj * uView * vec4(worldPos, 1.0);
}
)GLSL";

static const char* kParticleFS = R"GLSL(
#version 410 core
in vec2 vUV;
in vec4 vColor;
out vec4 FragColor;

void main() {
    vec2 p = vUV * 2.0 - 1.0;
    float d2 = dot(p, p);
    if (d2 > 1.0) discard;
    float radial = exp(-d2 * 3.5);
    FragColor = vec4(vColor.rgb, vColor.a * radial);
}
)GLSL";

ParticleSystem::~ParticleSystem() {
    destroy();
}

bool ParticleSystem::init(size_t maxParticles) {
    m_maxParticles = maxParticles;
    m_particles.reserve(maxParticles);
    m_gpuBuffer.reserve(maxParticles);

    if (!m_shader.compile(kParticleVS, kParticleFS, "ParticleShader")) {
        return false;
    }

    const float quadVerts[] = {
        -1.0f, -1.0f,
         1.0f, -1.0f,
        -1.0f,  1.0f,
         1.0f,  1.0f
    };

    gl::GenVertexArrays(1, &m_vao);
    gl::GenBuffers(1, &m_quadVbo);
    gl::GenBuffers(1, &m_instanceVbo);

    gl::BindVertexArray(m_vao);

    gl::BindBuffer(GL_ARRAY_BUFFER, m_quadVbo);
    gl::BufferData(GL_ARRAY_BUFFER, sizeof(quadVerts), quadVerts, GL_STATIC_DRAW);
    gl::EnableVertexAttribArray(0);
    gl::VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);

    gl::BindBuffer(GL_ARRAY_BUFFER, m_instanceVbo);
    gl::BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_maxParticles * sizeof(GpuParticle)), nullptr, GL_STREAM_DRAW);

    gl::EnableVertexAttribArray(1);
    gl::VertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle), reinterpret_cast<void*>(offsetof(GpuParticle, posSize)));
    gl::VertexAttribDivisor(1, 1);

    gl::EnableVertexAttribArray(2);
    gl::VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle), reinterpret_cast<void*>(offsetof(GpuParticle, color)));
    gl::VertexAttribDivisor(2, 1);

    gl::BindVertexArray(0);
    return true;
}

void ParticleSystem::destroy() {
    if (m_instanceVbo) { gl::DeleteBuffers(1, &m_instanceVbo); m_instanceVbo = 0; }
    if (m_quadVbo) { gl::DeleteBuffers(1, &m_quadVbo); m_quadVbo = 0; }
    if (m_vao) { gl::DeleteVertexArrays(1, &m_vao); m_vao = 0; }
    m_shader.destroy();
}

float ParticleSystem::randRange(float lo, float hi) {
    m_rngState ^= m_rngState << 13;
    m_rngState ^= m_rngState >> 17;
    m_rngState ^= m_rngState << 5;
    float t = static_cast<float>(m_rngState & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return lo + (hi - lo) * t;
}

void ParticleSystem::spawn(const Particle& p) {
    if (m_particles.size() < m_maxParticles) {
        m_particles.push_back(p);
    }
}

void ParticleSystem::emitGrindSparks(const glm::vec3& pos, const glm::vec3& vel, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.position = pos + glm::vec3(randRange(-0.08f, 0.08f), randRange(0.0f, 0.05f), randRange(-0.08f, 0.08f));
        p.velocity = -vel * randRange(0.15f, 0.45f) + glm::vec3(randRange(-2.5f, 2.5f), randRange(1.2f, 4.2f), randRange(-2.5f, 2.5f));
        float hot = randRange(0.0f, 1.0f);
        p.color = glm::vec4(4.5f, lerpf(1.4f, 3.2f, hot), lerpf(0.2f, 1.0f, hot), 1.0f);
        p.size = randRange(0.035f, 0.075f);
        p.maxLife = randRange(0.18f, 0.48f);
        p.life = p.maxLife;
        p.gravity = 12.0f;
        p.drag = 0.8f;
        p.floorY = std::max(0.02f, pos.y - 0.85f);
        p.additive = true;
        spawn(p);
    }
}

void ParticleSystem::emitPowerslideSmoke(const glm::vec3& pos, const glm::vec3& vel, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.position = pos + glm::vec3(randRange(-0.18f, 0.18f), 0.05f, randRange(-0.18f, 0.18f));
        p.velocity = -vel * 0.12f + glm::vec3(randRange(-0.8f, 0.8f), randRange(0.4f, 1.3f), randRange(-0.8f, 0.8f));
        p.color = glm::vec4(0.75f, 0.76f, 0.80f, 0.42f);
        p.size = randRange(0.18f, 0.42f);
        p.maxLife = randRange(0.35f, 0.75f);
        p.life = p.maxLife;
        p.gravity = -0.6f;
        p.drag = 2.5f;
        p.floorY = pos.y;
        p.additive = false;
        spawn(p);
    }
}

void ParticleSystem::emitLandingDust(const glm::vec3& pos, float impactSpeed, int count) {
    float scale = clampf(impactSpeed / 10.0f, 0.4f, 2.0f);
    for (int i = 0; i < count; ++i) {
        float ang = (static_cast<float>(i) / static_cast<float>(std::max(count, 1))) * TWO_PI + randRange(-0.2f, 0.2f);
        float spd = randRange(1.5f, 4.0f) * scale;
        Particle p;
        p.position = pos + glm::vec3(std::cos(ang) * 0.2f, 0.06f, std::sin(ang) * 0.2f);
        p.velocity = glm::vec3(std::cos(ang) * spd, randRange(0.3f, 1.4f) * scale, std::sin(ang) * spd);
        p.color = glm::vec4(0.72f, 0.68f, 0.62f, 0.48f);
        p.size = randRange(0.20f, 0.45f) * scale;
        p.maxLife = randRange(0.35f, 0.70f);
        p.life = p.maxLife;
        p.gravity = 1.5f;
        p.drag = 3.2f;
        p.floorY = pos.y;
        p.additive = false;
        spawn(p);
    }
}

void ParticleSystem::emitTrickBurst(const glm::vec3& pos, const glm::vec3& hdrColor, int count) {
    for (int i = 0; i < count; ++i) {
        float theta = randRange(0.0f, TWO_PI);
        float phi = randRange(-0.3f, 1.2f);
        float spd = randRange(2.5f, 7.0f);
        Particle p;
        p.position = pos + glm::vec3(0.0f, 0.6f, 0.0f);
        p.velocity = glm::vec3(std::cos(theta) * std::cos(phi) * spd, std::sin(phi) * spd + 1.5f, std::sin(theta) * std::cos(phi) * spd);
        p.color = glm::vec4(hdrColor, 1.0f);
        p.size = randRange(0.06f, 0.14f);
        p.maxLife = randRange(0.4f, 0.9f);
        p.life = p.maxLife;
        p.gravity = 6.0f;
        p.drag = 1.6f;
        p.floorY = std::max(0.02f, pos.y - 0.5f);
        p.additive = true;
        spawn(p);
    }
}

void ParticleSystem::emitAmbientMotes(const glm::vec3& centerPos, float radius, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.position = centerPos + glm::vec3(randRange(-radius, radius), randRange(0.5f, 12.0f), randRange(-radius, radius));
        p.velocity = glm::vec3(randRange(-0.3f, 0.3f), randRange(0.05f, 0.25f), randRange(-0.3f, 0.3f));
        p.color = glm::vec4(1.4f, 1.15f, 0.85f, 0.28f);
        p.size = randRange(0.04f, 0.09f);
        p.maxLife = randRange(3.0f, 6.0f);
        p.life = p.maxLife;
        p.gravity = 0.0f;
        p.drag = 0.1f;
        p.floorY = 0.02f;
        p.additive = true;
        spawn(p);
    }
}

void ParticleSystem::update(float dt) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;
    size_t i = 0;
    while (i < m_particles.size()) {
        auto& p = m_particles[i];
        p.life -= dt;
        if (p.life <= 0.0f) {
            m_particles[i] = m_particles.back();
            m_particles.pop_back();
            continue;
        }
        p.velocity.y -= p.gravity * dt;
        p.velocity *= std::max(0.0f, 1.0f - p.drag * dt);
        p.position += p.velocity * dt;
        if (p.position.y < p.floorY && p.gravity > 5.0f) {
            p.position.y = p.floorY;
            p.velocity.y = std::abs(p.velocity.y) * 0.45f;
        }
        ++i;
    }
}

void ParticleSystem::render(const glm::mat4& view, const glm::mat4& proj) {
    if (m_particles.empty() || !m_shader.isValid()) return;

    // Partition into alpha-blended (smoke/dust) first, then additive HDR (sparks/bursts)
    m_gpuBuffer.clear();
    m_gpuBuffer.reserve(m_particles.size());

    size_t alphaCount = 0;
    for (const auto& p : m_particles) {
        if (!p.additive) {
            float t = clampf(p.life / std::max(p.maxLife, 0.001f), 0.0f, 1.0f);
            float alpha = p.color.a * t;
            m_gpuBuffer.push_back({glm::vec4(p.position, p.size * (1.25f - 0.4f * t)), glm::vec4(p.color.r, p.color.g, p.color.b, alpha)});
            alphaCount++;
        }
    }
    size_t addCount = 0;
    for (const auto& p : m_particles) {
        if (p.additive) {
            float t = clampf(p.life / std::max(p.maxLife, 0.001f), 0.0f, 1.0f);
            float alpha = p.color.a * t;
            m_gpuBuffer.push_back({glm::vec4(p.position, p.size * (0.5f + 0.5f * t)), glm::vec4(p.color.r, p.color.g, p.color.b, alpha)});
            addCount++;
        }
    }

    // Orphan instance buffer to avoid GPU pipeline sync stalls
    gl::BindBuffer(GL_ARRAY_BUFFER, m_instanceVbo);
    gl::BufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(m_maxParticles * sizeof(GpuParticle)), nullptr, GL_STREAM_DRAW);
    gl::BufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(m_gpuBuffer.size() * sizeof(GpuParticle)), m_gpuBuffer.data());

    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);

    m_shader.use();
    m_shader.setMat4("uView", view);
    m_shader.setMat4("uProj", proj);
    gl::BindVertexArray(m_vao);

    if (alphaCount > 0) {
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        gl::DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(alphaCount));
    }
    if (addCount > 0) {
        // Re-point instance attribs to start of additive slice
        size_t byteOffset = alphaCount * sizeof(GpuParticle);
        gl::BindBuffer(GL_ARRAY_BUFFER, m_instanceVbo);
        gl::VertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle),
                                reinterpret_cast<void*>(byteOffset + offsetof(GpuParticle, posSize)));
        gl::VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle),
                                reinterpret_cast<void*>(byteOffset + offsetof(GpuParticle, color)));
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        gl::DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(addCount));
        // Restore base offsets
        gl::VertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle),
                                reinterpret_cast<void*>(offsetof(GpuParticle, posSize)));
        gl::VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GpuParticle),
                                reinterpret_cast<void*>(offsetof(GpuParticle, color)));
    }

    gl::BindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

} // namespace apex
