#include <gtest/gtest.h>
#include "game/TrickSystem.hpp"

using namespace apex;

TEST(TrickSystemTest, ComboMultiplierAndBank) {
    TrickSystem ts;
    ts.addTrick("Kickflip", 500, TrickCategory::Flip);
    ts.addTrick("50-50 Grind", 500, TrickCategory::Grind);
    ts.addTrick("Heelflip", 500, TrickCategory::Flip);

    EXPECT_TRUE(ts.hasActiveCombo());
    EXPECT_EQ(ts.currentMultiplier(), 3);
    EXPECT_EQ(ts.currentComboBase(), 1500);
    EXPECT_EQ(ts.currentComboTotal(), 4500);

    int64_t banked = ts.bankCombo(false);
    EXPECT_EQ(banked, 4500);
    EXPECT_EQ(ts.totalScore(), 4500);
    EXPECT_EQ(ts.bestCombo(), 4500);
    EXPECT_FALSE(ts.hasActiveCombo());
}

TEST(TrickSystemTest, StaleTrickDecay) {
    TrickSystem ts;
    ts.addTrick("Kickflip", 1000, TrickCategory::Flip);
    EXPECT_EQ(ts.currentComboBase(), 1000);

    // 2nd repeat = 75%
    ts.addTrick("Kickflip", 1000, TrickCategory::Flip);
    EXPECT_EQ(ts.currentComboBase(), 1750);

    // 3rd repeat = 50%
    ts.addTrick("Kickflip", 1000, TrickCategory::Flip);
    EXPECT_EQ(ts.currentComboBase(), 2250);
}

TEST(TrickSystemTest, SwitchBonusAndBailWipe) {
    TrickSystem ts;
    ts.addTrick("360 Flip", 1000, TrickCategory::Flip, true);
    EXPECT_EQ(ts.currentComboBase(), 1200);
    EXPECT_NE(ts.buildComboString().find("Switch 360 Flip"), std::string::npos);

    ts.bailCombo();
    EXPECT_FALSE(ts.hasActiveCombo());
    EXPECT_EQ(ts.totalScore(), 0);
    EXPECT_FALSE(ts.banners().empty());
    EXPECT_TRUE(ts.banners().back().isBail);
}

TEST(TrickSystemTest, ApexFlowUnlocksSpecialTricks) {
    TrickSystem ts;
    for (int i = 0; i < 10; ++i) {
        ts.addTrick("Trick" + std::to_string(i), 1500, TrickCategory::Flip);
    }
    EXPECT_TRUE(ts.isApexReady());

    TrickEntry specialFlip = TrickSystem::lookupFlipTrick(1, 1, ts.isApexReady());
    EXPECT_TRUE(specialFlip.isSpecial);
    EXPECT_GE(specialFlip.basePoints, 3000);

    TrickEntry specialGrind = TrickSystem::lookupGrindTrick(1, -1, 1.0f, ts.isApexReady());
    EXPECT_TRUE(specialGrind.isSpecial);
    EXPECT_EQ(specialGrind.name, "Darkslide");
}

TEST(TrickSystemTest, SpinBonusAndGaps) {
    TrickSystem ts;
    ts.addTrick("Indy", 500, TrickCategory::Grab);
    ts.applyAirSpinBonus(540, true);
    EXPECT_NE(ts.latestTrickName().find("FS 540 Indy"), std::string::npos);
    EXPECT_GT(ts.currentComboBase(), 500);

    ts.triggerGap("MEGA CANYON GAP", 5000);
    EXPECT_EQ(ts.currentMultiplier(), 2);
}

TEST(TrickSystemTest, AirHeightBonusRecentBankAndBannerCap) {
    TrickSystem ts;
    ts.addTrick("Kickflip", 500, TrickCategory::Flip);
    ts.applyAirHeightBonus(6.5f);
    EXPECT_GT(ts.currentComboBase(), 500);

    int64_t banked = ts.bankCombo(false);
    int64_t consumedScore = 0;
    int consumedTricks = 0;
    EXPECT_TRUE(ts.consumeRecentBank(consumedScore, consumedTricks));
    EXPECT_EQ(consumedScore, banked);
    EXPECT_EQ(consumedTricks, 2); // Kickflip + Big Air height bonus
    EXPECT_FALSE(ts.consumeRecentBank(consumedScore, consumedTricks));

    // Spam 8 gap banners -> capped to 5 and all IDs unique
    for (int i = 0; i < 8; ++i) {
        ts.triggerGap("Gap " + std::to_string(i), 1000);
    }
    EXPECT_LE(ts.banners().size(), 5u);
    for (size_t i = 1; i < ts.banners().size(); ++i) {
        EXPECT_GT(ts.banners()[i].id, ts.banners()[i - 1].id);
    }
}
