#include <gtest/gtest.h>
#include "game/ReplaySystem.hpp"
#include "game/ChallengeSystem.hpp"
#include "core/ProfileSave.hpp"

using namespace apex;

TEST(ReplaySystemTest, RingBufferRecordsWrapsAndScrubs) {
    ReplaySystem replay(60);

    for (int i = 0; i < 90; ++i) {
        ReplayFrame f;
        f.pose.position = glm::vec3(static_cast<float>(i), 0.0f, 0.0f);
        f.speedKmh = static_cast<float>(i);
        replay.recordFrame(f);
    }

    EXPECT_EQ(replay.frameCount(), 60u);
    replay.enterReplay();
    EXPECT_TRUE(replay.isReplaying());

    // Oldest frame after 90 writes into 60-slot ring buffer should be #30
    replay.setScrubNormalized(0.0f);
    EXPECT_NEAR(replay.currentFrame().pose.position.x, 30.0f, 1e-4f);

    // Newest frame should be #89
    replay.setScrubNormalized(1.0f);
    EXPECT_NEAR(replay.currentFrame().pose.position.x, 89.0f, 1e-4f);

    // Mid-frame slow-motion interpolation
    replay.setScrubNormalized(0.0f);
    replay.setPlaybackSpeed(0.5f);
    replay.setPaused(false);
    replay.updatePlayback(1.0f / 60.0f); // advances cursor by 0.5 frames
    ReplayFrame interp = replay.interpolatedFrame();
    EXPECT_NEAR(interp.pose.position.x, 30.5f, 0.05f);
}

TEST(ProfileSaveTest, JsonRoundTripPreservesAllFields) {
    PlayerProfile orig;
    orig.skaterName = "TONY_APEX";
    orig.bestSingleCombo = 123456;
    orig.bestTwoMinuteScore = 654321;
    orig.highestAirMeters = 14.5f;
    orig.longestGrindMeters = 42.2f;
    orig.discoveredGaps.insert("MEGA CANYON GAP");
    orig.completedChallenges.insert("combo_50k");
    orig.customization.deckStyle = DeckStyle::NeonCyberpunk;
    orig.customization.goofyStance = true;
    orig.graphics.timeOfDay = 22.5f;
    orig.graphics.wetness = 0.75f;
    orig.graphics.enableCameraShake = false;

    std::string serialized = orig.toJsonString();

    PlayerProfile loaded;
    ASSERT_TRUE(loaded.fromJsonString(serialized));
    EXPECT_EQ(loaded.skaterName, "TONY_APEX");
    EXPECT_EQ(loaded.bestSingleCombo, 123456);
    EXPECT_EQ(loaded.bestTwoMinuteScore, 654321);
    EXPECT_NEAR(loaded.highestAirMeters, 14.5f, 1e-3f);
    EXPECT_NEAR(loaded.longestGrindMeters, 42.2f, 1e-3f);
    EXPECT_EQ(loaded.discoveredGaps.count("MEGA CANYON GAP"), 1u);
    EXPECT_EQ(loaded.completedChallenges.count("combo_50k"), 1u);
    EXPECT_EQ(loaded.customization.deckStyle, DeckStyle::NeonCyberpunk);
    EXPECT_TRUE(loaded.customization.goofyStance);
    EXPECT_NEAR(loaded.graphics.timeOfDay, 22.5f, 1e-3f);
    EXPECT_NEAR(loaded.graphics.wetness, 0.75f, 1e-3f);
    EXPECT_FALSE(loaded.graphics.enableCameraShake);

    // Malformed / out-of-range JSON must sanitize without crashing
    PlayerProfile sanitized;
    ASSERT_TRUE(sanitized.fromJsonString(R"({"skaterName":123,"graphics":{"fovDegrees":999.0,"wetness":-5.0}})"));
    EXPECT_LE(sanitized.graphics.fovDegrees, 110.0f);
    EXPECT_GE(sanitized.graphics.wetness, 0.0f);
}

TEST(ChallengeSystemTest, UnlocksChallengesAndCollectibles) {
    PlayerProfile profile;
    ChallengeSystem cs;
    cs.init(profile);
    cs.startMode(GameMode::TwoMinuteAttack);

    WorldData world = WorldGenerator::generateSunsetBayMetropolis();
    TrickSystem tricks;
    tricks.addTrick("Supernova", 60000, TrickCategory::Special, false, true);
    tricks.bankCombo(false);

    // Stand right on top of letter_S
    glm::vec3 letterSPos = world.collectibles[0].position - glm::vec3(0, 0.9f, 0);
    bool pickedUp = cs.update(1.0f, letterSPos, 8.0f, 25.0f, tricks, world, profile);
    EXPECT_TRUE(pickedUp);

    EXPECT_EQ(cs.collectedSkateLetters(), 1);
    EXPECT_EQ(profile.completedChallenges.count("combo_10k"), 1u);
    EXPECT_EQ(profile.completedChallenges.count("combo_50k"), 1u);
    EXPECT_EQ(profile.completedChallenges.count("big_air_6m"), 1u);
    EXPECT_EQ(profile.completedChallenges.count("long_grind"), 1u);
    EXPECT_STREQ(cs.medalForScore(160000), "APEX PLATINUM");
}

TEST(ChallengeSystemTest, SkateHuntFinishesWhenAllLettersCollected) {
    PlayerProfile profile;
    ChallengeSystem cs;
    cs.init(profile);
    cs.startMode(GameMode::SkateHunt);

    WorldData world = WorldGenerator::generateSunsetBayMetropolis();
    TrickSystem tricks;

    for (const auto& c : world.collectibles) {
        if (c.type == CollectibleType::SkateLetter) {
            cs.update(0.1f, c.position - glm::vec3(0, 0.9f, 0), 0.0f, 0.0f, tricks, world, profile);
        }
    }
    EXPECT_EQ(cs.collectedSkateLetters(), 5);
    EXPECT_TRUE(cs.isRunFinished());
    EXPECT_EQ(profile.completedChallenges.count("skate_letters"), 1u);
}
