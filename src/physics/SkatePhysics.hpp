#pragma once

#include "physics/SpatialBVH.hpp"
#include "game/TrickSystem.hpp"
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <vector>
#include <string>

namespace apex {

enum class SkaterState {
    Grounded,
    Airborne,
    Grinding,
    Manual,
    Wallride,
    Bailed
};

struct GrindRail {
    std::string name;
    std::vector<glm::vec3> points;
    bool isMetal = true;
};

struct GapTrigger {
    std::string name;
    glm::vec3 startCenter{0.0f};
    glm::vec3 endCenter{0.0f};
    float radius = 4.5f;
    int bonusPoints = 1500;
};

struct SpeedPad {
    glm::vec3 position{0.0f};
    glm::vec3 direction{0.0f, 0.0f, 1.0f};
    float radius = 3.0f;
    float boostSpeed = 28.0f;
};

struct SkateInput {
    float steer = 0.0f;        // -1 (left) .. +1 (right)
    float throttle = 0.0f;     // -1 (brake/back) .. +1 (push/forward)
    bool ollieHeld = false;
    bool ollieReleased = false;
    bool grindPressed = false;
    bool flipPressed = false;
    bool grabHeld = false;
    bool manualPressed = false;
    bool powerslideHeld = false;
    bool revertPressed = false;
    bool spinLeft = false;
    bool spinRight = false;
};

struct PhysicsEvents {
    bool didOllie = false;
    bool didLand = false;
    bool didBail = false;
    bool didFlip = false;
    bool didStartGrind = false;
    bool didSwitchGrind = false;
    bool didStartWallride = false;
    bool didTriggerGap = false;
    bool didSpeedBoost = false;
    float landingImpactSpeed = 0.0f;
    float stepDistance = 0.0f;
    std::string triggeredGapName;
    glm::vec3 sparkPosition{0.0f};
    bool emitSparks = false;
    bool emitPowerslide = false;
};

class SkatePhysics {
public:
    void reset(const glm::vec3& spawnPos, float yawRad = 0.0f);

    PhysicsEvents step(float dt, const SkateInput& input, const SpatialBVH& bvh,
                       const std::vector<GrindRail>& rails,
                       const std::vector<GapTrigger>& gaps,
                       const std::vector<SpeedPad>& speedPads,
                       TrickSystem& tricks);

    // State accessors
    SkaterState state() const { return m_state; }
    const glm::vec3& position() const { return m_position; }
    const glm::vec3& velocity() const { return m_velocity; }
    const glm::vec3& forward() const { return m_forward; }
    const glm::vec3& up() const { return m_up; }
    float speed() const { return glm::length(m_velocity); }
    float speedKmh() const { return speed() * 3.6f; }
    float ollieCharge() const { return m_ollieCharge; }
    float leanAngle() const { return m_leanAngle; }
    float crouchFactor() const { return m_crouchFactor; }
    float pushPhase() const { return m_pushPhase; }
    float wheelSpinRad() const { return m_wheelSpin; }
    float balanceValue() const { return m_balance; }         // -1 .. +1 (bail if |b| >= 1)
    bool isSwitchStance() const { return m_switchStance; }
    bool isGrabbing() const { return m_grabActive; }
    bool isPowersliding() const { return m_powersliding; }
    const glm::vec3& boardSpinEuler() const { return m_boardSpinEuler; } // local flip animation
    float airTime() const { return m_airTime; }
    float peakAirHeight() const { return m_peakAirHeight; }
    float currentGrindDist() const { return m_currentGrindDist; }
    float bailTimer() const { return m_bailTimer; }
    uint8_t groundSurfaceType() const { return m_surfaceType; }
    float groundShadowY() const { return m_groundShadowY; }
    bool hasGroundShadow() const { return m_hasGroundShadow; }

    void toggleStance() { m_switchStance = !m_switchStance; }

private:
    void resolveWalls(glm::vec3& pos, glm::vec3& vel, float probeHeight, float radius, const SpatialBVH& bvh);
    void stepGrounded(float dt, const SkateInput& in, const SpatialBVH& bvh, TrickSystem& tricks, PhysicsEvents& ev);
    void stepAirborne(float dt, const SkateInput& in, const SpatialBVH& bvh, const std::vector<GrindRail>& rails, TrickSystem& tricks, PhysicsEvents& ev);
    void stepGrinding(float dt, const SkateInput& in, const std::vector<GrindRail>& rails, TrickSystem& tricks, PhysicsEvents& ev);
    void stepManual(float dt, const SkateInput& in, const SpatialBVH& bvh, TrickSystem& tricks, PhysicsEvents& ev);
    void stepWallride(float dt, const SkateInput& in, const SpatialBVH& bvh, TrickSystem& tricks, PhysicsEvents& ev);
    void stepBailed(float dt, const SpatialBVH& bvh);
    void checkGapsAndPads(const std::vector<GapTrigger>& gaps, const std::vector<SpeedPad>& speedPads, TrickSystem& tricks, PhysicsEvents& ev);
    bool trySnapToRail(const std::vector<GrindRail>& rails, const SkateInput& in, TrickSystem& tricks, PhysicsEvents& ev);
    void triggerOllie(float popMultiplier, TrickSystem& tricks, PhysicsEvents& ev);

    SkaterState m_state = SkaterState::Grounded;
    glm::vec3 m_position{0.0f, 0.2f, 0.0f};
    glm::vec3 m_velocity{0.0f};
    glm::vec3 m_forward{0.0f, 0.0f, -1.0f};
    glm::vec3 m_up{0.0f, 1.0f, 0.0f};

    float m_ollieCharge = 0.0f;
    float m_ollieBufferTimer = 0.0f;
    float m_coyoteTimer = 0.0f;
    float m_crouchFactor = 0.0f;
    float m_leanAngle = 0.0f;
    float m_pushPhase = 0.0f;
    float m_wheelSpin = 0.0f;
    float m_balance = 0.0f;
    float m_balanceVel = 0.0f;
    float m_airTime = 0.0f;
    float m_launchY = 0.0f;
    float m_peakAirHeight = 0.0f;
    float m_airSpinAccumDeg = 0.0f;
    float m_flipAnimTimer = 0.0f;
    float m_flipAnimDuration = 0.42f;
    glm::vec3 m_boardSpinRate{0.0f};
    glm::vec3 m_boardSpinEuler{0.0f};
    bool m_grabActive = false;
    bool m_powersliding = false;
    bool m_switchStance = false;
    float m_bailTimer = 0.0f;
    float m_railCooldown = 0.0f;
    float m_wallrideCooldown = 0.0f;
    float m_speedPadCooldown = 0.0f;
    float m_revertWindow = 0.0f;
    uint8_t m_surfaceType = 0;

    // Ground shadow probe for airborne landing precision
    float m_groundShadowY = 0.0f;
    bool m_hasGroundShadow = false;

    // Active rail grind tracking
    int m_railIdx = -1;
    int m_railSeg = 0;
    float m_railT = 0.0f;
    float m_railDir = 1.0f;
    float m_grindSpeed = 0.0f;
    float m_currentGrindDist = 0.0f;
    float m_grindBoardYaw = 0.0f;
    float m_grindBoardRoll = 0.0f;
    float m_grindGraceTimer = 0.0f;
    float m_grindSwitchCooldown = 0.0f;

    // Active wallride tracking
    glm::vec3 m_wallNormal{0.0f, 0.0f, 1.0f};
    float m_wallrideTimer = 0.0f;

    // Gap tracking (supports bidirectional gaps)
    int m_activeGapStartIdx = -1;
    bool m_activeGapReverse = false;
    float m_activeGapTimer = 0.0f;
};

} // namespace apex
