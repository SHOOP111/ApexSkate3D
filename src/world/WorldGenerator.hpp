#pragma once

#include "render/MeshBuilder.hpp"
#include "render/ProceduralTextures.hpp"
#include "physics/SpatialBVH.hpp"
#include "physics/SkatePhysics.hpp"
#include <glm/glm.hpp>
#include <vector>
#include <string>

namespace apex {

struct WorldBatch {
    MaterialId material = MaterialId::ConcretePlaza;
    MeshData mesh;
    glm::vec3 tint{1.0f};
    glm::vec3 emissiveColor{0.0f};
    float emissiveStrength = 0.0f;
};

struct WorldLight {
    glm::vec3 position{0.0f};
    glm::vec3 color{1.0f, 0.85f, 0.65f};
    float intensity = 25.0f;
    float radius = 32.0f;
};

struct DistrictWaypoint {
    std::string name;
    std::string description;
    glm::vec3 spawnPos{0.0f, 0.3f, 0.0f};
    float spawnYaw = 0.0f;
};

enum class CollectibleType {
    SkateLetter,
    GoldenTape
};

struct Collectible {
    std::string id;
    std::string label;
    CollectibleType type = CollectibleType::SkateLetter;
    glm::vec3 position{0.0f};
    bool collected = false;
};

struct WorldData {
    std::vector<WorldBatch> batches;
    SpatialBVH bvh;
    std::vector<GrindRail> rails;
    std::vector<GapTrigger> gaps;
    std::vector<SpeedPad> speedPads;
    std::vector<WorldLight> lights;
    std::vector<DistrictWaypoint> districts;
    std::vector<Collectible> collectibles;

    std::string findNearestDistrictName(const glm::vec3& pos) const;
};

namespace WorldGenerator {

WorldData generateSunsetBayMetropolis();

} // namespace WorldGenerator

} // namespace apex
