#pragma once

#include "physics/SkatePhysics.hpp"
#include "game/TrickSystem.hpp"
#include "game/ChallengeSystem.hpp"
#include "game/ReplaySystem.hpp"
#include "game/CameraController.hpp"
#include "world/WorldGenerator.hpp"
#include "core/ProfileSave.hpp"
#include <string>

struct GLFWwindow;

namespace apex {

struct HudActions {
    int teleportDistrictIndex = -1;
    bool restartRun = false;
    bool startTwoMinuteMode = false;
    bool startSkateHunt = false;
    bool startFreeSkate = false;
    bool toggleReplay = false;
    bool togglePause = false;
    bool saveProfile = false;
    bool quitGame = false;
};

class HudOverlay {
public:
    bool init(GLFWwindow* window);
    void shutdown();

    void toggleControls() { m_showControls = !m_showControls; }
    bool wantsMouseCapture() const;
    bool wantsKeyboardCapture() const;

    HudActions render(const SkatePhysics& physics,
                      const TrickSystem& tricks,
                      const ChallengeSystem& challenges,
                      ReplaySystem& replay,
                      CameraController& camera,
                      const WorldData& world,
                      PlayerProfile& profile,
                      bool isPaused,
                      float fps);

private:
    void drawGameplayHud(const SkatePhysics& physics,
                         const TrickSystem& tricks,
                         const ChallengeSystem& challenges,
                         const CameraController& camera,
                         const WorldData& world,
                         float fps);

    void drawBalanceMeter(float balance, bool vertical);
    void drawReplayBar(ReplaySystem& replay, CameraController& camera, HudActions& actions);
    void drawPauseMenu(const WorldData& world,
                       const ChallengeSystem& challenges,
                       PlayerProfile& profile,
                       HudActions& actions);

    bool m_initialized = false;
    bool m_showControls = true;
};

} // namespace apex
