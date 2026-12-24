#include <gtest/gtest.h>
#include "world/WorldGenerator.hpp"

using namespace apex;

TEST(WorldGeneratorTest, GeneratesCompleteSixDistrictMetropolis) {
    WorldData world = WorldGenerator::generateSunsetBayMetropolis();

    EXPECT_EQ(world.districts.size(), 6u);
    EXPECT_GE(world.batches.size(), 6u);
    EXPECT_GT(world.bvh.triangleCount(), 1500u);
    EXPECT_GE(world.rails.size(), 10u);
    EXPECT_GE(world.gaps.size(), 4u);
    EXPECT_GE(world.speedPads.size(), 3u);
    EXPECT_GE(world.lights.size(), 10u);
    EXPECT_GE(world.collectibles.size(), 7u);
}

TEST(WorldGeneratorTest, AllDistrictSpawnsHaveSolidGroundUnderneath) {
    WorldData world = WorldGenerator::generateSunsetBayMetropolis();

    for (const auto& d : world.districts) {
        RayHit hit = world.bvh.raycast(d.spawnPos + glm::vec3(0, 1.5f, 0), glm::vec3(0, -1, 0), 6.0f);
        EXPECT_TRUE(hit.hit) << "Missing ground under spawn for district: " << d.name;
        if (hit.hit) {
            EXPECT_GT(hit.normal.y, 0.7f) << "Spawn surface too steep for district: " << d.name;
        }
    }
}

TEST(WorldGeneratorTest, NearestDistrictLookupWorks) {
    WorldData world = WorldGenerator::generateSunsetBayMetropolis();
    for (const auto& d : world.districts) {
        std::string found = world.findNearestDistrictName(d.spawnPos);
        EXPECT_EQ(found, d.name);
    }
}
