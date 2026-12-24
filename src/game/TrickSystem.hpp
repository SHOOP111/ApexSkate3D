#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

namespace apex {

enum class TrickCategory {
    Flip,
    Grab,
    Grind,
    Manual,
    Air,
    Gap,
    Special
};

struct TrickEntry {
    std::string name;
    int basePoints = 0;
    TrickCategory category = TrickCategory::Flip;
    bool isSpecial = false;
};

struct ComboBannerEvent {
    uint64_t id = 0;
    std::string text;
    int64_t points = 0;
    bool isBail = false;
    bool isGap = false;
    bool isSpecial = false;
    float timer = 2.6f;
};

class TrickSystem {
public:
    void resetSession();
    void update(float dt);

    // Add a trick to the current active combo chain
    void addTrick(const std::string& name, int basePoints, TrickCategory cat, bool isSwitch = false, bool isSpecial = false);
    // Add continuous tick points (grinding / manualing / holding a grab)
    void addContinuousPoints(float pointsPerSec, float dt);
    // Add a spin bonus (180, 360, 540, 720, 900, 1080) to the latest air trick
    void applyAirSpinBonus(int spinDegrees, bool frontside);
    // Award big air height bonus on huge jumps
    void applyAirHeightBonus(float peakAirMeters);
    // Trigger a named world gap
    void triggerGap(const std::string& gapName, int bonusPoints);

    // Land the current combo cleanly -> banks base * multiplier into totalScore!
    int64_t bankCombo(bool cleanLanding = true);
    // Bail -> wipes active combo & drains Apex Flow
    void bailCombo();

    // Consume newly banked combo score & trick count since last poll (for audio/VFX/career stats)
    bool consumeRecentBank(int64_t& outScore, int& outTrickCount);

    // Lookup flip / grab / grind names by directional input
    static TrickEntry lookupFlipTrick(int dirX, int dirZ, bool specialReady);
    static TrickEntry lookupGrabTrick(int dirX, int dirZ, bool specialReady);
    static TrickEntry lookupGrindTrick(int dirX, int dirZ, float approachCos, bool specialReady);

    // Accessors
    bool hasActiveCombo() const { return !m_comboTricks.empty(); }
    int64_t totalScore() const { return m_totalScore; }
    int64_t bestCombo() const { return m_bestCombo; }
    int64_t currentComboBase() const { return static_cast<int64_t>(m_comboBasePoints); }
    int currentMultiplier() const { return m_multiplier; }
    int64_t currentComboTotal() const { return static_cast<int64_t>(m_comboBasePoints) * m_multiplier; }
    float apexFlow() const { return m_apexFlow; } // 0..100
    bool isApexReady() const { return m_apexFlow >= 100.0f; }
    int tricksLandedCount() const { return m_tricksLanded; }

    std::string buildComboString() const;
    const std::vector<ComboBannerEvent>& banners() const { return m_banners; }
    const std::string& latestTrickName() const { return m_latestTrickName; }

private:
    int64_t m_totalScore = 0;
    int64_t m_bestCombo = 0;
    int m_tricksLanded = 0;

    double m_comboBasePoints = 0.0;
    int m_multiplier = 0;
    float m_apexFlow = 0.0f; // 0..100 special meter

    std::vector<std::string> m_comboTricks;
    std::unordered_map<std::string, int> m_repeatCount;
    std::string m_latestTrickName;
    std::vector<ComboBannerEvent> m_banners;
    uint64_t m_nextBannerId = 1;
    int64_t m_recentBankedScore = 0;
    int m_recentBankedTricks = 0;

    void pushBanner(const std::string& text, int64_t points, bool isBail, bool isGap, bool isSpecial, float duration);
};

} // namespace apex
