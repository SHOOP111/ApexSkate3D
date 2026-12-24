#include "physics/SpatialBVH.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

void SpatialBVH::clear() {
    m_tris.clear();
    m_triIndices.clear();
    m_nodes.clear();
}

void SpatialBVH::addTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, uint8_t surfaceType) {
    glm::vec3 n = glm::cross(b - a, c - a);
    float len2 = glm::dot(n, n);
    if (len2 < 1e-10f) return; // Skip degenerate triangles
    n *= (1.0f / std::sqrt(len2));
    m_tris.push_back({a, b, c, n, surfaceType});
}

void SpatialBVH::build() {
    m_nodes.clear();
    m_triIndices.resize(m_tris.size());
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_tris.size()); ++i) {
        m_triIndices[i] = i;
    }
    if (!m_tris.empty()) {
        m_nodes.reserve(m_tris.size() * 2);
        buildRecursive(0, static_cast<uint32_t>(m_tris.size()));
    }
}

int SpatialBVH::buildRecursive(uint32_t start, uint32_t count) {
    int nodeIdx = static_cast<int>(m_nodes.size());
    m_nodes.push_back({});

    AABB bounds;
    AABB centroidBounds;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& t = m_tris[m_triIndices[start + i]];
        bounds.expand(t.v0);
        bounds.expand(t.v1);
        bounds.expand(t.v2);
        glm::vec3 c = (t.v0 + t.v1 + t.v2) * (1.0f / 3.0f);
        centroidBounds.expand(c);
    }
    m_nodes[nodeIdx].bounds = bounds;

    if (count <= 6) {
        m_nodes[nodeIdx].firstTri = start;
        m_nodes[nodeIdx].triCount = count;
        return nodeIdx;
    }

    glm::vec3 extent = centroidBounds.max - centroidBounds.min;
    int axis = 0;
    if (extent.y > extent.x && extent.y >= extent.z) axis = 1;
    else if (extent.z > extent.x && extent.z >= extent.y) axis = 2;

    if (extent[axis] < 1e-5f) {
        m_nodes[nodeIdx].firstTri = start;
        m_nodes[nodeIdx].triCount = count;
        return nodeIdx;
    }

    uint32_t mid = count / 2;
    std::nth_element(m_triIndices.begin() + start, m_triIndices.begin() + start + mid, m_triIndices.begin() + start + count,
                     [&](uint32_t ia, uint32_t ib) {
                         const auto& ta = m_tris[ia];
                         const auto& tb = m_tris[ib];
                         float ca = (ta.v0[axis] + ta.v1[axis] + ta.v2[axis]);
                         float cb = (tb.v0[axis] + tb.v1[axis] + tb.v2[axis]);
                         return ca < cb;
                     });

    int left = buildRecursive(start, mid);
    int right = buildRecursive(start + mid, count - mid);
    m_nodes[nodeIdx].left = left;
    m_nodes[nodeIdx].right = right;
    return nodeIdx;
}

bool SpatialBVH::intersectRayAABB(const glm::vec3& origin, const glm::vec3& invDir, const AABB& box, float maxDist) {
    float t1 = (box.min.x - origin.x) * invDir.x;
    float t2 = (box.max.x - origin.x) * invDir.x;
    float tmin = std::min(t1, t2);
    float tmax = std::max(t1, t2);

    t1 = (box.min.y - origin.y) * invDir.y;
    t2 = (box.max.y - origin.y) * invDir.y;
    tmin = std::max(tmin, std::min(t1, t2));
    tmax = std::min(tmax, std::max(t1, t2));

    t1 = (box.min.z - origin.z) * invDir.z;
    t2 = (box.max.z - origin.z) * invDir.z;
    tmin = std::max(tmin, std::min(t1, t2));
    tmax = std::min(tmax, std::max(t1, t2));

    return tmax >= std::max(0.0f, tmin) && tmin <= maxDist;
}

bool SpatialBVH::intersectRayTri(const glm::vec3& origin, const glm::vec3& dir, const CollisionTri& tri, float& outT) {
    constexpr float EPS = 1e-6f;
    glm::vec3 e1 = tri.v1 - tri.v0;
    glm::vec3 e2 = tri.v2 - tri.v0;
    glm::vec3 h = glm::cross(dir, e2);
    float a = glm::dot(e1, h);
    if (std::abs(a) < EPS) return false;

    float f = 1.0f / a;
    glm::vec3 s = origin - tri.v0;
    float u = f * glm::dot(s, h);
    if (u < -1e-4f || u > 1.0001f) return false;

    glm::vec3 q = glm::cross(s, e1);
    float v = f * glm::dot(dir, q);
    if (v < -1e-4f || u + v > 1.0002f) return false;

    float t = f * glm::dot(e2, q);
    if (t >= 0.0f) {
        outT = t;
        return true;
    }
    return false;
}

RayHit SpatialBVH::raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist) const {
    RayHit best;
    best.distance = maxDist;
    if (m_nodes.empty()) return best;

    glm::vec3 d = safeNormalize(dir, glm::vec3(0, -1, 0));
    glm::vec3 invDir(
        std::abs(d.x) > 1e-8f ? 1.0f / d.x : 1e8f,
        std::abs(d.y) > 1e-8f ? 1.0f / d.y : 1e8f,
        std::abs(d.z) > 1e-8f ? 1.0f / d.z : 1e8f
    );
    raycastNode(0, origin, invDir, maxDist, best);
    if (best.hit) {
        best.point = origin + d * best.distance;
    }
    return best;
}

void SpatialBVH::raycastNode(int nodeIdx, const glm::vec3& origin, const glm::vec3& invDir, float maxDist, RayHit& best) const {
    const auto& node = m_nodes[nodeIdx];
    if (!intersectRayAABB(origin, invDir, node.bounds, best.distance)) return;

    if (node.triCount > 0) {
        glm::vec3 d(
            std::abs(invDir.x) < 1e7f ? 1.0f / invDir.x : 0.0f,
            std::abs(invDir.y) < 1e7f ? 1.0f / invDir.y : 0.0f,
            std::abs(invDir.z) < 1e7f ? 1.0f / invDir.z : 0.0f
        );
        d = safeNormalize(d, glm::vec3(0, -1, 0));
        for (uint32_t i = 0; i < node.triCount; ++i) {
            const auto& tri = m_tris[m_triIndices[node.firstTri + i]];
            float t = 0.0f;
            if (intersectRayTri(origin, d, tri, t) && t < best.distance) {
                best.hit = true;
                best.distance = t;
                best.normal = (glm::dot(tri.normal, d) <= 0.0f) ? tri.normal : -tri.normal;
                best.surfaceType = tri.surfaceType;
            }
        }
        return;
    }

    if (node.left >= 0) raycastNode(node.left, origin, invDir, maxDist, best);
    if (node.right >= 0) raycastNode(node.right, origin, invDir, maxDist, best);
}

glm::vec3 SpatialBVH::closestPointOnTri(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c) {
    glm::vec3 ab = b - a;
    glm::vec3 ac = c - a;
    glm::vec3 ap = p - a;
    float d1 = glm::dot(ab, ap);
    float d2 = glm::dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return a;

    glm::vec3 bp = p - b;
    float d3 = glm::dot(ab, bp);
    float d4 = glm::dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return b;

    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        float v = d1 / (d1 - d3);
        return a + ab * v;
    }

    glm::vec3 cp = p - c;
    float d5 = glm::dot(ab, cp);
    float d6 = glm::dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return c;

    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        float w = d2 / (d2 - d6);
        return a + ac * w;
    }

    float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return b + (c - b) * w;
    }

    float denom = 1.0f / (va + vb + vc);
    float v = vb * denom;
    float w = vc * denom;
    return a + ab * v + ac * w;
}

SphereHit SpatialBVH::querySphere(const glm::vec3& center, float radius) const {
    SphereHit best;
    if (m_nodes.empty()) return best;
    sphereNode(0, center, radius, best);
    return best;
}

void SpatialBVH::sphereNode(int nodeIdx, const glm::vec3& center, float radius, SphereHit& best) const {
    const auto& node = m_nodes[nodeIdx];
    if (!node.bounds.intersectsSphere(center, radius)) return;

    if (node.triCount > 0) {
        for (uint32_t i = 0; i < node.triCount; ++i) {
            const auto& tri = m_tris[m_triIndices[node.firstTri + i]];
            glm::vec3 closest = closestPointOnTri(center, tri.v0, tri.v1, tri.v2);
            glm::vec3 diff = center - closest;
            float dist2 = glm::dot(diff, diff);
            if (dist2 < radius * radius) {
                float dist = std::sqrt(std::max(dist2, 1e-10f));
                float pen = radius - dist;
                if (!best.hit || pen > best.penetration) {
                    best.hit = true;
                    best.penetration = pen;
                    best.point = closest;
                    best.normal = (dist > 1e-4f) ? (diff / dist) : tri.normal;
                    best.surfaceType = tri.surfaceType;
                }
            }
        }
        return;
    }

    if (node.left >= 0) sphereNode(node.left, center, radius, best);
    if (node.right >= 0) sphereNode(node.right, center, radius, best);
}

} // namespace apex
