#pragma once

#include "world/WorldGenerator.hpp"
#include "game/TrickSystem.hpp"
#include "core/ProfileSave.hpp"
#include <string>
#include <vector>

namespace apex {

enum class GameMode {
    FreeSkate,
    TwoMinuteAttack,
    SkateHunt
};

struct ChallengeGoal {
    std::string id;
    std::string title;
    std::string description;
    bool completed = false;
};

class ChallengeSystem {
public:
    void init(const PlayerProfile& profile);
    void startMode(GameMode mode);
    // Returns true if a collectible was just picked up this frame
    bool update(float dt, const glm::vec3& skaterPos, float peakAir, float grindDist,
                const TrickSystem& tricks, WorldData& world, PlayerProfile& profile);

    GameMode mode() const { return m_mode; }
    float timeRemaining() const { return m_timeRemaining; }
    bool isRunFinished() const { return m_runFinished; }
    int collectedSkateLetters() const { return m_skateLettersCollected; }
    int collectedGoldenTapes() const { return m_tapesCollected; }
    const std::vector<ChallengeGoal>& goals() const { return m_goals; }
    const char* medalForScore(int64_t score) const;

private:
    GameMode m_mode = GameMode::FreeSkate;
    float m_timeRemaining = 120.0f;
    bool m_runFinished = false;
    int m_skateLettersCollected = 0;
    int m_tapesCollected = 0;
    std::vector<ChallengeGoal> m_goals;
};

} // namespace apex
