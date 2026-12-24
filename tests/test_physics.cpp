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

    PhysicsEvents ev = phys.step(1.0f / 60.0f, {}, bvh, {}, {}, pads, tricks);
    EXPECT_TRUE(ev.didSpeedBoost);
    EXPECT_GE(phys.speed(), 31.0f);
}

TEST(SkatePhysicsTest, SweptLandingPreventsHighSpeedTunneling) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    // Drop from 30m high so terminal downward speed is > 24 m/s
    phys.reset({0.0f, 30.0f, 0.0f}, 0.0f);

    bool landed = false;
    for (int i = 0; i < 240; ++i) {
        PhysicsEvents ev = phys.step(1.0f / 60.0f, {}, bvh, {}, {}, {}, tricks);
        if (ev.didLand) landed = true;
    }
    EXPECT_TRUE(landed);
    EXPECT_EQ(phys.state(), SkaterState::Grounded);
    EXPECT_GT(phys.position().y, -0.25f);
}

TEST(SkatePhysicsTest, ClosedLoopRailGrindAndMidRailSwitch) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;

    // Square closed-loop coping rail at y = 0.8
    std::vector<GrindRail> rails = {
        {"Loop Coping", {{0, 0.8f, 0}, {6, 0.8f, 0}, {6, 0.8f, -6}, {0, 0.8f, -6}, {0, 0.8f, 0}}, true}
    };

    phys.reset({1.0f, 1.0f, 0.0f}, -1.5707963f); // facing +X along first segment
    SkateInput push;
    push.throttle = 1.0f;
    for (int i = 0; i < 12; ++i) phys.step(1.0f / 60.0f, push, bvh, rails, {}, {}, tricks);
    push.ollieReleased = true;
    phys.step(1.0f / 60.0f, push, bvh, rails, {}, {}, tricks);

    SkateInput grind;
    grind.grindPressed = true;
    bool started = false;
    bool switched = false;
    for (int i = 0; i < 180; ++i) {
        SkateInput in = grind;
        if (started && !switched && i % 20 == 0) {
            in.flipPressed = true;
            in.steer = 1.0f;
        }
        PhysicsEvents ev = phys.step(1.0f / 60.0f, in, bvh, rails, {}, {}, tricks);
        if (ev.didStartGrind) started = true;
        if (ev.didSwitchGrind) switched = true;
    }

    EXPECT_TRUE(started);
    EXPECT_TRUE(switched);
    EXPECT_GT(phys.currentGrindDist(), 8.0f);
}

TEST(SkatePhysicsTest, ManualToggleAndBidirectionalGap) {
    SpatialBVH bvh = makeFlatWorld();
    SkatePhysics phys;
    TrickSystem tricks;
    phys.reset({0, 0.2f, 5.0f}, 0.0f);

    // Push forward to gain speed
    SkateInput push;
    push.throttle = 1.0f;
    for (int i = 0; i < 30; ++i) phys.step(1.0f / 60.0f, push, bvh, {}, {}, {}, tricks);

    // Enter manual with M
    SkateInput man;
    man.manualPressed = true;
    phys.step(1.0f / 60.0f, man, bvh, {}, {}, {}, tricks);
    EXPECT_EQ(phys.state(), SkaterState::Manual);

    // Exit manual cleanly by pressing M again
    phys.step(1.0f / 60.0f, man, bvh, {}, {}, {}, tricks);
    EXPECT_EQ(phys.state(), SkaterState::Grounded);

    // Bidirectional gap: start at endCenter and jump to startCenter
    std::vector<GapTrigger> gaps = {
        {"Reverse Test Gap", {0, 0, -2.0f}, {0, 0, 2.0f}, 3.5f, 2000}
    };
    phys.reset({0, 0.2f, 2.0f}, 0.0f); // near endCenter, facing -Z toward startCenter
    for (int i = 0; i < 20; ++i) phys.step(1.0f / 60.0f, push, bvh, {}, gaps, {}, tricks);
    SkateInput pop;
    pop.ollieReleased = true;
    phys.step(1.0f / 60.0f, pop, bvh, {}, gaps, {}, tricks);

    bool triggered = false;
    for (int i = 0; i < 60; ++i) {
        PhysicsEvents ev = phys.step(1.0f / 60.0f, {}, bvh, {}, gaps, {}, tricks);
        if (ev.didTriggerGap) triggered = true;
    }
    EXPECT_TRUE(triggered);
}
