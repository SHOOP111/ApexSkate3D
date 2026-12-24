#include "game/ChallengeSystem.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

void ChallengeSystem::init(const PlayerProfile& profile) {
    m_goals = {
        {"combo_10k",   "Flow State",         "Land a 10,000+ point single combo", false},
        {"combo_50k",   "Apex Legend",        "Land a 50,000+ point single combo", false},
        {"big_air_6m",  "Sky High",           "Reach 6+ meters of air height", false},
        {"long_grind",  "Rail Baron",         "Grind 20+ meters in a single rail", false},
        {"skate_hunt",  "S-K-A-T-E Master",   "Collect all 5 S-K-A-T-E letters", false},
        {"golden_tapes","Tape Collector",     "Find all 3 Golden Tapes", false},
        {"gap_hunter",  "Metropolis Explorer","Trigger 3 named world gaps", false}
    };
    for (auto& g : m_goals) {
        g.completed = (profile.completedChallenges.count(g.id) > 0);
    }
}

void ChallengeSystem::startMode(GameMode mode) {
    m_mode = mode;
    m_runFinished = false;
    m_timeRemaining = (mode == GameMode::TwoMinuteAttack) ? 120.0f : 0.0f;
}

bool ChallengeSystem::update(float dt, const glm::vec3& skaterPos, float peakAir, float grindDist,
                             const TrickSystem& tricks, WorldData& world, PlayerProfile& profile) {
    if (!std::isfinite(dt) || dt < 0.0f) dt = 0.0f;

    if (m_mode == GameMode::TwoMinuteAttack && !m_runFinished) {
        m_timeRemaining = std::max(0.0f, m_timeRemaining - dt);
        if (m_timeRemaining <= 0.0f && !tricks.hasActiveCombo()) {
            m_runFinished = true;
            if (tricks.totalScore() > profile.bestTwoMinuteScore) {
                profile.bestTwoMinuteScore = tricks.totalScore();
            }
        }
    }

    // Collectibles pickup check
    bool pickedUp = false;
    m_skateLettersCollected = 0;
    m_tapesCollected = 0;
    for (auto& c : world.collectibles) {
        if (!c.collected && glm::distance(skaterPos + glm::vec3(0, 0.9f, 0), c.position) < 2.2f) {
            c.collected = true;
            pickedUp = true;
        }
        if (c.collected) {
            if (c.type == CollectibleType::SkateLetter) m_skateLettersCollected++;
            else m_tapesCollected++;
        }
    }

    if (m_mode == GameMode::SkateHunt && !m_runFinished && m_skateLettersCollected >= 5) {
        m_runFinished = true;
    }

    // Update profile stats
    if (tricks.bestCombo() > profile.bestSingleCombo) profile.bestSingleCombo = tricks.bestCombo();
    if (peakAir > profile.highestAirMeters) profile.highestAirMeters = peakAir;
    if (grindDist > profile.longestGrindMeters) profile.longestGrindMeters = grindDist;

    auto markDone = [&](const std::string& id) {
        for (auto& g : m_goals) {
            if (g.id == id && !g.completed) {
                g.completed = true;
                profile.completedChallenges.insert(id);
            }
        }
    };

    if (tricks.bestCombo() >= 10000) markDone("combo_10k");
    if (tricks.bestCombo() >= 50000) markDone("combo_50k");
    if (peakAir >= 6.0f) markDone("big_air_6m");
    if (grindDist >= 20.0f) markDone("long_grind");
    if (m_skateLettersCollected >= 5) markDone("skate_hunt");
    if (m_tapesCollected >= 3) markDone("golden_tapes");
    if (profile.discoveredGaps.size() >= 3) markDone("gap_hunter");

    return pickedUp;
}

const char* ChallengeSystem::medalForScore(int64_t score) const {
    if (score >= 150000) return "APEX PLATINUM";
    if (score >= 75000)  return "GOLD MEDAL";
    if (score >= 30000)  return "SILVER MEDAL";
    if (score >= 10000)  return "BRONZE MEDAL";
    return "ROOKIE";
}

} // namespace apex
