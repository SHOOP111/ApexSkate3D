#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

namespace apex {

struct AABB {
    glm::vec3 min{1e30f};
    glm::vec3 max{-1e30f};

    void expand(const glm::vec3& p) {
        min = glm::min(min, p);
        max = glm::max(max, p);
    }
    void expand(const AABB& other) {
        min = glm::min(min, other.min);
        max = glm::max(max, other.max);
    }
    glm::vec3 center() const { return (min + max) * 0.5f; }
    bool intersectsSphere(const glm::vec3& c, float r) const {
        glm::vec3 clamped = glm::clamp(c, min, max);
        glm::vec3 d = c - clamped;
        return glm::dot(d, d) <= r * r;
    }
};

struct CollisionTri {
    glm::vec3 v0, v1, v2;
    glm::vec3 normal;
    uint8_t surfaceType = 0; // 0=concrete, 1=asphalt, 2=wood, 3=metal, 4=grass
};

struct RayHit {
    bool hit = false;
    float distance = 1e30f;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    uint8_t surfaceType = 0;
};

struct SphereHit {
    bool hit = false;
    glm::vec3 point{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float penetration = 0.0f;
    uint8_t surfaceType = 0;
};

class SpatialBVH {
public:
    void clear();
    void addTriangle(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, uint8_t surfaceType = 0);
    void build();

    RayHit raycast(const glm::vec3& origin, const glm::vec3& dir, float maxDist) const;
    SphereHit querySphere(const glm::vec3& center, float radius) const;

    size_t triangleCount() const { return m_tris.size(); }

private:
    struct Node {
        AABB bounds;
        int left = -1;
        int right = -1;
        uint32_t firstTri = 0;
        uint32_t triCount = 0;
    };

    int buildRecursive(uint32_t start, uint32_t count);
    void raycastNode(int nodeIdx, const glm::vec3& origin, const glm::vec3& invDir, float maxDist, RayHit& best) const;
    void sphereNode(int nodeIdx, const glm::vec3& center, float radius, SphereHit& best) const;

    static bool intersectRayAABB(const glm::vec3& origin, const glm::vec3& invDir, const AABB& box, float maxDist);
    static bool intersectRayTri(const glm::vec3& origin, const glm::vec3& dir, const CollisionTri& tri, float& outT);
    static glm::vec3 closestPointOnTri(const glm::vec3& p, const glm::vec3& a, const glm::vec3& b, const glm::vec3& c);

    std::vector<CollisionTri> m_tris;
    std::vector<uint32_t> m_triIndices;
    std::vector<Node> m_nodes;
};

} // namespace apex
