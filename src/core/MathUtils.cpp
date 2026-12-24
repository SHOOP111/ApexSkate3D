#include "core/MathUtils.hpp"
#include <cmath>

namespace apex {

glm::mat3 basisFromForwardUp(const glm::vec3& forward, const glm::vec3& up) {
    glm::vec3 f = safeNormalize(forward, glm::vec3(0.0f, 0.0f, 1.0f));
    glm::vec3 u = safeNormalize(up, glm::vec3(0.0f, 1.0f, 0.0f));
    if (std::abs(glm::dot(f, u)) > 0.999f) {
        u = (std::abs(f.y) < 0.9f) ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
    }
    glm::vec3 r = safeNormalize(glm::cross(u, f), glm::vec3(1.0f, 0.0f, 0.0f));
    glm::vec3 trueUp = safeNormalize(glm::cross(f, r), glm::vec3(0.0f, 1.0f, 0.0f));
    // Column 0 = Right, Column 1 = Up, Column 2 = Forward
    return glm::mat3(r, trueUp, f);
}

uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float hash2D(int x, int y, uint32_t seed) {
    uint32_t h = hashU32(static_cast<uint32_t>(x) * 374761393u +
                         static_cast<uint32_t>(y) * 668265263u +
                         seed * 1442695041u);
    return static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

static int wrapInt(int v, int period) {
    if (period <= 0) return 0;
    int r = v % period;
    return r < 0 ? r + period : r;
}

float valueNoise2D(float x, float y, int periodX, int periodY, uint32_t seed) {
    if (periodX <= 0 || periodY <= 0) return 0.0f;
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float xf = x - static_cast<float>(xi);
    float yf = y - static_cast<float>(yi);

    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);

    int x0 = wrapInt(xi, periodX);
    int x1 = wrapInt(xi + 1, periodX);
    int y0 = wrapInt(yi, periodY);
    int y1 = wrapInt(yi + 1, periodY);

    float n00 = hash2D(x0, y0, seed);
    float n10 = hash2D(x1, y0, seed);
    float n01 = hash2D(x0, y1, seed);
    float n11 = hash2D(x1, y1, seed);

    float nx0 = lerpf(n00, n10, u);
    float nx1 = lerpf(n01, n11, u);
    return lerpf(nx0, nx1, v);
}

float fbmTileable2D(float u, float v, int baseFreq, int octaves, float persistence, uint32_t seed) {
    if (baseFreq <= 0 || octaves <= 0) return 0.0f;
    float total = 0.0f;
    float amp = 1.0f;
    float maxAmp = 0.0f;
    int freq = baseFreq;
    for (int i = 0; i < octaves; ++i) {
        total += valueNoise2D(u * static_cast<float>(freq), v * static_cast<float>(freq), freq, freq, seed + static_cast<uint32_t>(i) * 131u) * amp;
        maxAmp += amp;
        amp *= persistence;
        freq *= 2;
    }
    return maxAmp > 0.0f ? (total / maxAmp) : 0.0f;
}

float worleyTileable2D(float u, float v, int cells, uint32_t seed) {
    if (cells <= 0) return 0.0f;
    float x = u * static_cast<float>(cells);
    float y = v * static_cast<float>(cells);
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float minDist2 = 100.0f;

    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int cx = wrapInt(xi + dx, cells);
            int cy = wrapInt(yi + dy, cells);
            float px = static_cast<float>(xi + dx) + hash2D(cx, cy, seed);
            float py = static_cast<float>(yi + dy) + hash2D(cx, cy, seed + 97u);
            float ddx = px - x;
            float ddy = py - y;
            float d2 = ddx * ddx + ddy * ddy;
            if (d2 < minDist2) minDist2 = d2;
        }
    }
    return clampf(std::sqrt(minDist2), 0.0f, 1.0f);
}

float closestPointOnSegment(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, glm::vec3& outClosest) {
    glm::vec3 ab = b - a;
    float len2 = glm::dot(ab, ab);
    if (len2 < 1e-8f) {
        outClosest = a;
        return 0.0f;
    }
    float t = clampf(glm::dot(p - a, ab) / len2, 0.0f, 1.0f);
    outClosest = a + ab * t;
    return t;
}

} // namespace apex
