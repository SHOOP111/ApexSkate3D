#pragma once

#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

namespace apex {

struct Vertex {
    glm::vec3 position{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    glm::vec2 uv{0.0f};
    glm::vec4 tangent{1.0f, 0.0f, 0.0f, 1.0f}; // xyz = tangent, w = handedness
    glm::vec3 color{1.0f};
};

struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;

    void clear() {
        vertices.clear();
        indices.clear();
    }

    void append(const MeshData& other, const glm::mat4& transform = glm::mat4(1.0f));
    void computeTangents();
};

namespace MeshBuilder {

// Basic primitives
MeshData createBox(const glm::vec3& size, const glm::vec3& color = glm::vec3(1.0f), float uvScale = 0.25f);
MeshData createCylinder(float radiusBottom, float radiusTop, float height, int segments = 20, const glm::vec3& color = glm::vec3(1.0f));
MeshData createSphere(float radius, int stacks = 14, int slices = 20, const glm::vec3& color = glm::vec3(1.0f));
MeshData createCapsule(float radius, float height, int segments = 16, const glm::vec3& color = glm::vec3(1.0f));

// Skatepark architectural primitives
// Quarter-pipe facing +Z (flat entry at z = +depth/2, coping at z = -depth/2, height = height)
MeshData createQuarterPipe(float width, float height, float depth, int curveSegments = 16, float deckDepth = 1.4f, const glm::vec3& color = glm::vec3(1.0f));

// Bank / Kicker ramp facing +Z (low edge at +depth/2, high edge at -depth/2)
MeshData createRamp(float width, float height, float depth, const glm::vec3& color = glm::vec3(1.0f));

// Concave circular or oval bowl carved downward from y=0 to y=-depth
MeshData createBowl(float radiusX, float radiusZ, float depth, float lipRadius, int radialSegs = 40, int profileSegs = 12, const glm::vec3& color = glm::vec3(1.0f));

// Staircase ascending toward -Z
MeshData createStairs(float width, float totalHeight, float totalDepth, int numSteps, const glm::vec3& color = glm::vec3(1.0f));

// Tubular grind rail along a polyline with support posts
MeshData createTubeRail(const std::vector<glm::vec3>& points, float radius = 0.055f, bool addPosts = true, float groundY = 0.0f, const glm::vec3& color = glm::vec3(1.0f));

// High-detail skateboard deck with concave and curved nose/tail kicks
MeshData createSkateDeck(float length = 0.82f, float width = 0.215f, float thickness = 0.014f);

// Ground plane with subdivided grid for large open world
MeshData createGroundPlane(float sizeX, float sizeZ, float uvTileSize = 4.0f, const glm::vec3& color = glm::vec3(1.0f));

// Volcano / Pyramid skate obstacle (flat top platform with sloped 4-sided banks)
MeshData createVolcano(float baseWidth, float baseDepth, float topWidth, float topDepth, float height, const glm::vec3& color = glm::vec3(1.0f));

// Faceted octahedron / diamond for collectibles
MeshData createDiamond(float radius, float height, const glm::vec3& color = glm::vec3(1.0f));

} // namespace MeshBuilder

} // namespace apex
