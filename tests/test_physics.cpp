#include <gtest/gtest.h>
#include "physics/SkatePhysics.hpp"
#include "render/MeshBuilder.hpp"

using namespace apex;

static SpatialBVH makeFlatWorld() {
    SpatialBVH bvh;
    MeshData ground = MeshBuilder::createGroundPlane(200.0f, 200.0f, 4.0f);
    for (size_t i = 0; i + 2 < ground.indices.size(); i += 3) {
        bvh.addTriangle(ground.vertices[ground.indices[i]].position,
                        ground.vertices[ground.indices[i + 1]].position,
                        ground.vertices[ground.indices[i + 2]].position, 0);
    }
    bvh.build();
    return bvh;
}

TEST(SkatePhysicsTest, PushAcceleratesAndMovesForward) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    phys.reset({0, 0.2f, 0}, 0.0f);

    SkateInput in;
    in.throttle = 1.0f;
    for (int i = 0; i < 60; ++i) {
        phys.step(1.0f / 60.0f, in, bvh, {}, {}, {}, tricks);
    }

    EXPECT_EQ(phys.state(), SkaterState::Grounded);
    EXPECT_GT(phys.speed(), 8.0f);
    EXPECT_LT(phys.position().z, -4.0f); // Facing -Z by default
}

TEST(SkatePhysicsTest, OllieJumpFlipAndCleanLandingBanksCombo) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    phys.reset({0, 0.2f, 0}, 0.0f);

    // Gain forward speed
    SkateInput push;
    push.throttle = 1.0f;
    for (int i = 0; i < 45; ++i) phys.step(1.0f / 60.0f, push, bvh, {}, {}, {}, tricks);

    // Charge ollie then release
    SkateInput charge;
    charge.ollieHeld = true;
    for (int i = 0; i < 15; ++i) phys.step(1.0f / 60.0f, charge, bvh, {}, {}, {}, tricks);

    SkateInput pop;
    pop.ollieReleased = true;
    PhysicsEvents popEv = phys.step(1.0f / 60.0f, pop, bvh, {}, {}, {}, tricks);
    EXPECT_TRUE(popEv.didOllie);
    EXPECT_EQ(phys.state(), SkaterState::Airborne);

    // Trigger a Kickflip right after launch
    SkateInput flip;
    flip.flipPressed = true;
    flip.steer = -1.0f;
    PhysicsEvents flipEv = phys.step(1.0f / 60.0f, flip, bvh, {}, {}, {}, tricks);
    EXPECT_TRUE(flipEv.didFlip);
    EXPECT_TRUE(tricks.hasActiveCombo());

    // Coast until landing and bank combo
    SkateInput neutral;
    bool landed = false;
    for (int i = 0; i < 120; ++i) {
        PhysicsEvents ev = phys.step(1.0f / 60.0f, neutral, bvh, {}, {}, {}, tricks);
        if (ev.didLand) landed = true;
    }
    EXPECT_TRUE(landed);
    EXPECT_EQ(phys.state(), SkaterState::Grounded);
    EXPECT_GT(tricks.totalScore(), 0);
}

TEST(SkatePhysicsTest, RailGrindSnapAndSparks) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    phys.reset({0, 1.0f, 5.0f}, 0.0f);

    std::vector<GrindRail> rails = {
        {"Test Flatbar", {{0, 0.8f, 6.0f}, {0, 0.8f, -14.0f}}, true}
    };

    // Launch into air moving toward -Z over rail
    SkateInput pop;
    pop.throttle = 1.0f;
    for (int i = 0; i < 10; ++i) phys.step(1.0f / 60.0f, pop, bvh, rails, {}, {}, tricks);
    pop.ollieReleased = true;
    phys.step(1.0f / 60.0f, pop, bvh, rails, {}, {}, tricks);

    // Hold grind button while near rail
    SkateInput grindIn;
    grindIn.grindPressed = true;
    bool startedGrind = false;
    bool emittedSparks = false;
    for (int i = 0; i < 60; ++i) {
        PhysicsEvents ev = phys.step(1.0f / 60.0f, grindIn, bvh, rails, {}, {}, tricks);
        if (ev.didStartGrind) startedGrind = true;
        if (ev.emitSparks) emittedSparks = true;
    }

    EXPECT_TRUE(startedGrind);
    EXPECT_TRUE(emittedSparks);
    EXPECT_GT(phys.currentGrindDist(), 2.0f);
}

TEST(SkatePhysicsTest, SpeedPadBoostsVelocity) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    phys.reset({0, 0.2f, 0}, 0.0f);

    std::vector<SpeedPad> pads = {
        {{0, 0.1f, 0}, {0, 0, -1}, 3.0f, 32.0f}
    };

    phys.step(1.0f / 60.0f, {}, bvh, {}, {}, pads, tricks);
    EXPECT_GE(phys.speed(), 31.0f);
}
