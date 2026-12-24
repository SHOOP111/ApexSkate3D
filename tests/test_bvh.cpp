#include <gtest/gtest.h>
#include "physics/SpatialBVH.hpp"
#include "render/MeshBuilder.hpp"

using namespace apex;

TEST(SpatialBVHTest, RaycastFlatGround) {
    SpatialBVH bvh;
    bvh.addTriangle({-10, 0, 10}, {10, 0, 10}, {10, 0, -10}, 1);
    bvh.addTriangle({-10, 0, 10}, {10, 0, -10}, {-10, 0, -10}, 1);
    bvh.build();

    EXPECT_EQ(bvh.triangleCount(), 2u);

    RayHit hit = bvh.raycast({0, 5, 0}, {0, -1, 0}, 10.0f);
    ASSERT_TRUE(hit.hit);
    EXPECT_NEAR(hit.distance, 5.0f, 1e-4f);
    EXPECT_NEAR(hit.point.y, 0.0f, 1e-4f);
    EXPECT_GT(hit.normal.y, 0.99f);
    EXPECT_EQ(hit.surfaceType, 1u);

    RayHit miss = bvh.raycast({25, 5, 0}, {0, -1, 0}, 10.0f);
    EXPECT_FALSE(miss.hit);
}

TEST(SpatialBVHTest, RaycastQuarterPipeNormals) {
    MeshData qp = MeshBuilder::createQuarterPipe(10.0f, 4.0f, 4.0f, 16, 1.5f);
    SpatialBVH bvh;
    for (size_t i = 0; i + 2 < qp.indices.size(); i += 3) {
        bvh.addTriangle(qp.vertices[qp.indices[i]].position,
                        qp.vertices[qp.indices[i + 1]].position,
                        qp.vertices[qp.indices[i + 2]].position, 0);
    }
    bvh.build();
    EXPECT_GT(bvh.triangleCount(), 50u);

    // Mid-curve point should hit with sloped normal
    RayHit hit = bvh.raycast({0.0f, 6.0f, 1.5f}, {0.0f, -1.0f, 0.0f}, 10.0f);
    ASSERT_TRUE(hit.hit);
    EXPECT_GT(hit.point.y, 0.2f);
    EXPECT_LT(hit.point.y, 3.8f);
    EXPECT_GT(hit.normal.y, 0.1f);
    EXPECT_GT(hit.normal.z, 0.1f);
}

TEST(SpatialBVHTest, SphereCollisionAgainstWall) {
    MeshData wall = MeshBuilder::createBox({10.0f, 4.0f, 1.0f});
    SpatialBVH bvh;
    for (size_t i = 0; i + 2 < wall.indices.size(); i += 3) {
        bvh.addTriangle(wall.vertices[wall.indices[i]].position,
                        wall.vertices[wall.indices[i + 1]].position,
                        wall.vertices[wall.indices[i + 2]].position, 0);
    }
    bvh.build();

    SphereHit hit = bvh.querySphere({0.0f, 0.0f, 0.75f}, 0.5f);
    ASSERT_TRUE(hit.hit);
    EXPECT_NEAR(hit.penetration, 0.25f, 1e-3f);
    EXPECT_GT(hit.normal.z, 0.9f);

    SphereHit farAway = bvh.querySphere({0.0f, 0.0f, 5.0f}, 0.5f);
    EXPECT_FALSE(farAway.hit);
}

TEST(SpatialBVHTest, RejectsDegenerateTriangles) {
    SpatialBVH bvh;
    bvh.addTriangle({0, 0, 0}, {0, 0, 0}, {1, 0, 0}, 0);
    bvh.build();
    EXPECT_EQ(bvh.triangleCount(), 0u);
}

TEST(SpatialBVHTest, MultiContactSphereQueryResolvesCorner) {
    SpatialBVH bvh;
    // Wall 1 along X=0 facing +X
    bvh.addTriangle({0, 0, -5}, {0, 0, 5}, {0, 5, 5}, 0);
    bvh.addTriangle({0, 0, -5}, {0, 5, 5}, {0, 5, -5}, 0);
    // Wall 2 along Z=0 facing +Z
    bvh.addTriangle({-5, 0, 0}, {5, 0, 0}, {5, 5, 0}, 0);
    bvh.addTriangle({-5, 0, 0}, {5, 5, 0}, {-5, 5, 0}, 0);
    bvh.build();

    SphereHit contacts[8];
    int count = bvh.querySphereMulti({0.25f, 1.5f, 0.25f}, 0.5f, contacts, 8);
    EXPECT_GE(count, 2);

    bool hasX = false, hasZ = false;
    for (int i = 0; i < count; ++i) {
        if (std::abs(contacts[i].normal.x) > 0.9f) hasX = true;
        if (std::abs(contacts[i].normal.z) > 0.9f) hasZ = true;
    }
    EXPECT_TRUE(hasX);
    EXPECT_TRUE(hasZ);
}

TEST(SpatialBVHTest, HandlesInvalidAndZeroInputsGracefully) {
    SpatialBVH bvh;
    bvh.addTriangle({-5, 0, 5}, {5, 0, 5}, {5, 0, -5}, 2);
    bvh.build();

    // Zero-length ray direction or negative maxDist should safely miss
    EXPECT_FALSE(bvh.raycast({0, 2, 0}, {0, 0, 0}, 10.0f).hit);
    EXPECT_FALSE(bvh.raycast({0, 2, 0}, {0, -1, 0}, -1.0f).hit);
    EXPECT_FALSE(bvh.querySphere({0, 0.2f, 0}, 0.0f).hit);
    EXPECT_GT(bvh.nodeCount(), 0u);
}
