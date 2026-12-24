#include "physics/SpatialBVH.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace apex {

void SpatialBVH::clear() {
    m_tris.clear();
    m_nodes.clear();
}

void SpatialBVH::addTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, uint8_t surfaceType) {
    if (!isFiniteVec3(a) || !isFiniteVec3(b) || !isFiniteVec3(c)) return;
    glm::vec3 n = glm::cross(b - a, c - a);
    float len2 = glm::dot(n, n);
    if (len2 < 1e-10f) return; // Skip degenerate triangles
    n *= (1.0f / std::sqrt(len2));
    m_tris.push_back({a, b, c, n, surfaceType});
}

void SpatialBVH::build() {
    m_nodes.clear();
    if (m_tris.empty()) return;

    std::vector<TriBuildInfo> infos(m_tris.size());
    for (uint32_t i = 0; i < static_cast<uint32_t>(m_tris.size()); ++i) {
        const auto& t = m_tris[i];
        AABB b;
        b.expand(t.v0);
        b.expand(t.v1);
        b.expand(t.v2);
        infos[i].bounds = b;
        infos[i].centroid = (t.v0 + t.v1 + t.v2) * (1.0f / 3.0f);
        infos[i].triIdx = i;
    }

    m_nodes.reserve(m_tris.size() * 2);
    buildRecursive(infos, 0, static_cast<uint32_t>(infos.size()));

    // Reorder m_tris directly into leaf order to eliminate indirection during traversal!
    std::vector<CollisionTri> ordered;
    ordered.reserve(m_tris.size());
    for (const auto& info : infos) {
        ordered.push_back(m_tris[info.triIdx]);
    }
    m_tris.swap(ordered);
}

int SpatialBVH::buildRecursive(std::vector<TriBuildInfo>& infos, uint32_t start, uint32_t count) {
    int nodeIdx = static_cast<int>(m_nodes.size());
    m_nodes.push_back({});

    AABB bounds;
    AABB centroidBounds;
    for (uint32_t i = 0; i < count; ++i) {
        bounds.expand(infos[start + i].bounds);
        centroidBounds.expand(infos[start + i].centroid);
    }
    m_nodes[nodeIdx].bounds = bounds;

    constexpr uint32_t kLeafMax = 4;
    if (count <= kLeafMax) {
        m_nodes[nodeIdx].firstTri = start;
        m_nodes[nodeIdx].triCount = count;
        return nodeIdx;
    }

    // Binned Surface Area Heuristic (SAH) across all 3 axes (8 bins)
    constexpr int kBins = 8;
    struct Bin {
        AABB bounds;
        uint32_t count = 0;
    };

    float bestCost = 1e30f;
    int bestAxis = -1;
    int bestSplitBin = -1;
    glm::vec3 cExtent = centroidBounds.max - centroidBounds.min;

    for (int axis = 0; axis < 3; ++axis) {
        if (cExtent[axis] < 1e-5f) continue;

        std::array<Bin, kBins> bins{};
        float invExtent = static_cast<float>(kBins) / cExtent[axis];
        float cMin = centroidBounds.min[axis];

        for (uint32_t i = 0; i < count; ++i) {
            int b = static_cast<int>((infos[start + i].centroid[axis] - cMin) * invExtent);
            b = std::clamp(b, 0, kBins - 1);
            bins[b].count++;
            bins[b].bounds.expand(infos[start + i].bounds);
        }

        std::array<float, kBins - 1> leftArea{};
        std::array<uint32_t, kBins - 1> leftCount{};
        AABB lBox;
        uint32_t lSum = 0;
        for (int i = 0; i < kBins - 1; ++i) {
            lSum += bins[i].count;
            if (bins[i].count > 0) lBox.expand(bins[i].bounds);
            leftCount[i] = lSum;
            leftArea[i] = lBox.surfaceArea();
        }

        AABB rBox;
        uint32_t rSum = 0;
        for (int i = kBins - 1; i > 0; --i) {
            rSum += bins[i].count;
            if (bins[i].count > 0) rBox.expand(bins[i].bounds);
            uint32_t lC = leftCount[i - 1];
            if (lC == 0 || rSum == 0) continue;
            float cost = leftArea[i - 1] * static_cast<float>(lC) + rBox.surfaceArea() * static_cast<float>(rSum);
            if (cost < bestCost) {
                bestCost = cost;
                bestAxis = axis;
                bestSplitBin = i;
            }
        }
    }

    uint32_t mid = count / 2;
    if (bestAxis >= 0) {
        float cMin = centroidBounds.min[bestAxis];
        float invExtent = static_cast<float>(kBins) / cExtent[bestAxis];
        auto pivot = std::partition(infos.begin() + start, infos.begin() + start + count,
            [&](const TriBuildInfo& info) {
                int b = static_cast<int>((info.centroid[bestAxis] - cMin) * invExtent);
                b = std::clamp(b, 0, kBins - 1);
                return b < bestSplitBin;
            });
        mid = static_cast<uint32_t>(pivot - (infos.begin() + start));
    } else {
        int axis = 0;
        if (cExtent.y > cExtent.x && cExtent.y >= cExtent.z) axis = 1;
        else if (cExtent.z > cExtent.x && cExtent.z >= cExtent.y) axis = 2;

        if (cExtent[axis] < 1e-5f) {
            m_nodes[nodeIdx].firstTri = start;
            m_nodes[nodeIdx].triCount = count;
            return nodeIdx;
        }
        std::nth_element(infos.begin() + start, infos.begin() + start + mid, infos.begin() + start + count,
            [axis](const TriBuildInfo& a, const TriBuildInfo& b) {
                return a.centroid[axis] < b.centroid[axis];
            });
    }

    if (mid == 0 || mid == count) {
        mid = count / 2;
    }

    int left = buildRecursive(infos, start, mid);
    int right = buildRecursive(infos, start + mid, count - mid);
    m_nodes[nodeIdx].left = left;
    m_nodes[nodeIdx].right = right;
    return nodeIdx;
}

bool SpatialBVH::intersectRayAABB(const glm::vec3& origin, const glm::vec3& invDir, const AABB& box, float maxDist, float& outTNear) {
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

    outTNear = std::max(0.0f, tmin);
    return tmax >= outTNear && tmin <= maxDist;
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
    if (m_nodes.empty() || maxDist <= 0.0f || !isFiniteVec3(origin) || !isFiniteVec3(dir)) return best;
    float dirLenSq = glm::dot(dir, dir);
    if (dirLenSq < 1e-12f) return best;

    glm::vec3 d = dir * (1.0f / std::sqrt(dirLenSq));
    glm::vec3 invDir(
        std::abs(d.x) > 1e-8f ? 1.0f / d.x : (d.x >= 0.0f ? 1e30f : -1e30f),
        std::abs(d.y) > 1e-8f ? 1.0f / d.y : (d.y >= 0.0f ? 1e30f : -1e30f),
        std::abs(d.z) > 1e-8f ? 1.0f / d.z : (d.z >= 0.0f ? 1e30f : -1e30f)
    );

    float rootNear = 0.0f;
    if (!intersectRayAABB(origin, invDir, m_nodes[0].bounds, best.distance, rootNear)) {
        return best;
    }

    int stack[64];
    int sp = 0;
    stack[sp++] = 0;

    while (sp > 0) {
        const auto& node = m_nodes[stack[--sp]];
        if (node.triCount > 0) {
            for (uint32_t i = 0; i < node.triCount; ++i) {
                const auto& tri = m_tris[node.firstTri + i];
                float t = 0.0f;
                if (intersectRayTri(origin, d, tri, t) && t < best.distance) {
                    best.hit = true;
                    best.distance = t;
                    best.normal = (glm::dot(tri.normal, d) <= 0.0f) ? tri.normal : -tri.normal;
                    best.surfaceType = tri.surfaceType;
                }
            }
            continue;
        }

        float nearL = 1e30f, nearR = 1e30f;
        bool hitL = (node.left >= 0) && intersectRayAABB(origin, invDir, m_nodes[node.left].bounds, best.distance, nearL);
        bool hitR = (node.right >= 0) && intersectRayAABB(origin, invDir, m_nodes[node.right].bounds, best.distance, nearR);

        if (hitL && hitR) {
            // Push farther child first so nearer child is popped & visited first!
            if (nearL <= nearR) {
                if (sp < 63) stack[sp++] = node.right;
                if (sp < 63) stack[sp++] = node.left;
            } else {
                if (sp < 63) stack[sp++] = node.left;
                if (sp < 63) stack[sp++] = node.right;
            }
        } else if (hitL) {
            if (sp < 63) stack[sp++] = node.left;
        } else if (hitR) {
            if (sp < 63) stack[sp++] = node.right;
        }
    }

    if (best.hit) {
        best.point = origin + d * best.distance;
    }
    return best;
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
    if (m_nodes.empty() || radius <= 0.0f || !isFiniteVec3(center)) return best;

    float r2 = radius * radius;
    int stack[64];
    int sp = 0;
    if (m_nodes[0].bounds.intersectsSphere(center, radius)) {
        stack[sp++] = 0;
    }

    while (sp > 0) {
        const auto& node = m_nodes[stack[--sp]];
        if (node.triCount > 0) {
            for (uint32_t i = 0; i < node.triCount; ++i) {
                const auto& tri = m_tris[node.firstTri + i];
                glm::vec3 closest = closestPointOnTri(center, tri.v0, tri.v1, tri.v2);
                glm::vec3 diff = center - closest;
                float dist2 = glm::dot(diff, diff);
                if (dist2 < r2) {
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
            continue;
        }
        if (node.left >= 0 && m_nodes[node.left].bounds.intersectsSphere(center, radius) && sp < 63) {
            stack[sp++] = node.left;
        }
        if (node.right >= 0 && m_nodes[node.right].bounds.intersectsSphere(center, radius) && sp < 63) {
            stack[sp++] = node.right;
        }
    }
    return best;
}

int SpatialBVH::querySphereMulti(const glm::vec3& center, float radius, SphereHit* outHits, int maxHits) const {
    if (m_nodes.empty() || radius <= 0.0f || !outHits || maxHits <= 0 || !isFiniteVec3(center)) return 0;

    int count = 0;
    float r2 = radius * radius;
    int stack[64];
    int sp = 0;
    if (m_nodes[0].bounds.intersectsSphere(center, radius)) {
        stack[sp++] = 0;
    }

    while (sp > 0) {
        const auto& node = m_nodes[stack[--sp]];
        if (node.triCount > 0) {
            for (uint32_t i = 0; i < node.triCount; ++i) {
                const auto& tri = m_tris[node.firstTri + i];
                glm::vec3 closest = closestPointOnTri(center, tri.v0, tri.v1, tri.v2);
                glm::vec3 diff = center - closest;
                float dist2 = glm::dot(diff, diff);
                if (dist2 < r2) {
                    float dist = std::sqrt(std::max(dist2, 1e-10f));
                    float pen = radius - dist;
                    SphereHit h;
                    h.hit = true;
                    h.penetration = pen;
                    h.point = closest;
                    h.normal = (dist > 1e-4f) ? (diff / dist) : tri.normal;
                    h.surfaceType = tri.surfaceType;

                    if (count < maxHits) {
                        outHits[count++] = h;
                    } else {
                        // Replace shallowest contact if this one is deeper
                        int minIdx = 0;
                        for (int k = 1; k < maxHits; ++k) {
                            if (outHits[k].penetration < outHits[minIdx].penetration) minIdx = k;
                        }
                        if (h.penetration > outHits[minIdx].penetration) {
                            outHits[minIdx] = h;
                        }
                    }
                }
            }
            continue;
        }
        if (node.left >= 0 && m_nodes[node.left].bounds.intersectsSphere(center, radius) && sp < 63) {
            stack[sp++] = node.left;
        }
        if (node.right >= 0 && m_nodes[node.right].bounds.intersectsSphere(center, radius) && sp < 63) {
            stack[sp++] = node.right;
        }
    }
    return count;
}

} // namespace apex
