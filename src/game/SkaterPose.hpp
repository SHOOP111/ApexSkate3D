#pragma once

#include "physics/SkatePhysics.hpp"
#include <glm/glm.hpp>

namespace apex {

struct SkaterPoseSnapshot {
    glm::vec3 position{0.0f};
    glm::vec3 forward{0.0f, 0.0f, -1.0f};
    glm::vec3 up{0.0f, 1.0f, 0.0f};
    glm::vec3 boardSpinEuler{0.0f};
    SkaterState state = SkaterState::Grounded;
    float leanAngle = 0.0f;
    float crouchFactor = 0.0f;
    float pushPhase = 0.0f;
    float wheelSpin = 0.0f;
    float balance = 0.0f;
    float bailTimer = 0.0f;
    bool grabbing = false;
    bool switchStance = false;
    bool apexReady = false;
    float groundShadowY = 0.0f;
    bool hasGroundShadow = false;

    static SkaterPoseSnapshot fromPhysics(const SkatePhysics& phys, bool apexReady) {
        SkaterPoseSnapshot s;
        s.position = phys.position();
        s.forward = phys.forward();
        s.up = phys.up();
        s.boardSpinEuler = phys.boardSpinEuler();
        s.state = phys.state();
        s.leanAngle = phys.leanAngle();
        s.crouchFactor = phys.crouchFactor();
        s.pushPhase = phys.pushPhase();
        s.wheelSpin = phys.wheelSpinRad();
        s.balance = phys.balanceValue();
        s.bailTimer = phys.bailTimer();
        s.grabbing = phys.isGrabbing();
        s.switchStance = phys.isSwitchStance();
        s.apexReady = apexReady;
        s.groundShadowY = phys.groundShadowY();
        s.hasGroundShadow = phys.hasGroundShadow();
        return s;
    }
};

} // namespace apex
