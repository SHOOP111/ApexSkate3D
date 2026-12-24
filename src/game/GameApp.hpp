#pragma once

#include "render/PBRRenderer.hpp"
#include "render/ParticleSystem.hpp"
#include "world/WorldGenerator.hpp"
#include "physics/SkatePhysics.hpp"
#include "game/TrickSystem.hpp"
#include "game/SkaterModel.hpp"
#include "game/CameraController.hpp"
#include "game/ReplaySystem.hpp"
#include "game/ChallengeSystem.hpp"
#include "audio/AudioEngine.hpp"
#include "ui/HudOverlay.hpp"
#include "core/ProfileSave.hpp"
#include <vector>

struct GLFWwindow;

namespace apex {

class GameApp {
public:
    bool init(int width = 1600, int height = 900, bool headlessAudio = false);
    void run(int maxFrames = -1);
    void shutdown();

private:
    void pollInput(float dt);
    void updateSimulation(float dt);
    void renderFrame();
    void teleportToDistrict(int index);

    GLFWwindow* m_window = nullptr;
    int m_width = 1600;
    int m_height = 900;

    PBRRenderer m_renderer;
    ParticleSystem m_particles;
    WorldData m_world;
    std::vector<int> m_worldMeshHandles;
    int m_collectibleBoxMesh = -1;

    SkatePhysics m_physics;
    TrickSystem m_tricks;
    SkaterModel m_skaterModel;
    CameraController m_camera;
    ReplaySystem m_replay{1800};
    ChallengeSystem m_challenges;
    AudioEngine m_audio;
    HudOverlay m_hud;
    PlayerProfile m_profile;

    SkateInput m_input{};
    bool m_paused = false;
    bool m_prevSpace = false;
    bool m_prevJ = false;
    bool m_prevL = false;
    bool m_prevM = false;
    bool m_prevF = false;
    bool m_prevC = false;
    bool m_prevR = false;
    bool m_prevEsc = false;
    bool m_prevTab = false;
    bool m_prevH = false;
    bool m_prevDigit[6] = {};

    double m_lastMouseX = 0.0;
    double m_lastMouseY = 0.0;
    bool m_firstMouse = true;
    float m_mouseDeltaX = 0.0f;
    float m_mouseDeltaY = 0.0f;

    float m_elapsedTime = 0.0f;
    float m_moteAccum = 0.0f;
    float m_fps = 60.0f;
    int m_currentDistrict = 0;
};

} // namespace apex
