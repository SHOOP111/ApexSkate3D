#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace apex {

constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 6.28318530717958647692f;
constexpr float HALF_PI = 1.57079632679489661923f;
constexpr float DEG2RAD = PI / 180.0f;
constexpr float RAD2DEG = 180.0f / PI;

inline float clampf(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline float smoothstepf(float edge0, float edge1, float x) {
    float denom = edge1 - edge0;
    if (std::abs(denom) < 1e-8f) return (x >= edge1) ? 1.0f : 0.0f;
    float t = clampf((x - edge0) / denom, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline float dampf(float current, float target, float lambda, float dt) {
    if (dt <= 0.0f || lambda <= 0.0f) return current;
    return lerpf(current, target, 1.0f - std::exp(-lambda * dt));
}

inline glm::vec3 dampVec3(const glm::vec3& current, const glm::vec3& target, float lambda, float dt) {
    if (dt <= 0.0f || lambda <= 0.0f) return current;
    return glm::mix(current, target, 1.0f - std::exp(-lambda * dt));
}

inline float wrapAngleRad(float a) {
    if (!std::isfinite(a)) return 0.0f;
    a = std::fmod(a + PI, TWO_PI);
    if (a < 0.0f) a += TWO_PI;
    return a - PI;
}

inline bool isFiniteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

inline glm::vec3 safeNormalize(const glm::vec3& v, const glm::vec3& fallback = glm::vec3(0.0f, 1.0f, 0.0f)) {
    if (!isFiniteVec3(v)) return fallback;
    float len2 = glm::dot(v, v);
    if (len2 < 1e-10f) return fallback;
    return v * (1.0f / std::sqrt(len2));
}

inline glm::vec3 projectOntoPlane(const glm::vec3& v, const glm::vec3& normal) {
    return v - normal * glm::dot(v, normal);
}

// Build a right-handed rotation matrix from forward and up vectors
glm::mat3 basisFromForwardUp(const glm::vec3& forward, const glm::vec3& up);

// Deterministic hash & procedural noise for textures and world details
uint32_t hashU32(uint32_t x);
float hash2D(int x, int y, uint32_t seed = 0);
float valueNoise2D(float x, float y, int periodX, int periodY, uint32_t seed = 0);
float fbmTileable2D(float u, float v, int baseFreq, int octaves, float persistence, uint32_t seed = 0);
float worleyTileable2D(float u, float v, int cells, uint32_t seed = 0);

// Closest point on line segment AB to point P, returns t in [0, 1]
float closestPointOnSegment(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, glm::vec3& outClosest);

} // namespace apex
