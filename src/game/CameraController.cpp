#include "game/CameraController.hpp"
#include "core/MathUtils.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace apex {

void CameraController::reset(const glm::vec3& targetPos, const glm::vec3& forward) {
    m_smoothForward = safeNormalize(glm::vec3(forward.x, 0.0f, forward.z), glm::vec3(0, 0, -1));
    m_pos = targetPos - m_smoothForward * 4.8f + glm::vec3(0.0f, 2.1f, 0.0f);
    m_lookAt = targetPos + glm::vec3(0.0f, 1.1f, 0.0f);
    m_orbitYaw = std::atan2(m_smoothForward.x, m_smoothForward.z);
    m_orbitPitch = 0.22f;
    m_shakeIntensity = 0.0f;
}

void CameraController::addShake(float intensity) {
    m_shakeIntensity = clampf(std::max(m_shakeIntensity, intensity), 0.0f, 1.0f);
}

void CameraController::cycleMode() {
    int next = (static_cast<int>(m_mode) + 1) % static_cast<int>(CameraMode::Count);
    m_mode = static_cast<CameraMode>(next);
}

const char* CameraController::modeName() const {
    switch (m_mode) {
        case CameraMode::DynamicFollow: return "Dynamic Follow";
        case CameraMode::FisheyeLow:    return "Skate-Video Fisheye";
        case CameraMode::Orbit:         return "Orbit Cam";
        case CameraMode::FreeDrone:     return "Free Drone Cam";
        default: return "Follow";
    }
}

void CameraController::update(float dt, const glm::vec3& targetPos, const glm::vec3& targetForward,
                              const glm::vec3& targetVel, SkaterState state, float baseFovDeg,
                              float mouseDeltaX, float mouseDeltaY, float droneForward, float droneRight, float droneUp,
                              const SpatialBVH* bvh) {
    if (!std::isfinite(dt) || dt <= 0.0f) return;

    m_shakePhase += dt * 45.0f;
    m_shakeIntensity = std::max(0.0f, m_shakeIntensity - dt * 2.8f);

    float speed = glm::length(targetVel);
    float speedFrac = clampf(speed / 32.0f, 0.0f, 1.0f);

    if (m_mode == CameraMode::FreeDrone) {
        m_orbitYaw -= mouseDeltaX * 0.004f;
        m_orbitPitch = clampf(m_orbitPitch - mouseDeltaY * 0.004f, -1.35f, 1.35f);
        glm::vec3 fwd(std::sin(m_orbitYaw) * std::cos(m_orbitPitch), std::sin(m_orbitPitch), std::cos(m_orbitYaw) * std::cos(m_orbitPitch));
        glm::vec3 right = safeNormalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        float moveSpd = 22.0f * dt;
        m_pos += fwd * (droneForward * moveSpd) + right * (droneRight * moveSpd) + glm::vec3(0, droneUp * moveSpd, 0);
        m_lookAt = m_pos + fwd * 5.0f;
        m_currentFov = dampf(m_currentFov, baseFovDeg, 8.0f, dt);
        return;
    }

    if (m_mode == CameraMode::Orbit) {
        m_orbitYaw -= mouseDeltaX * 0.005f;
        m_orbitPitch = clampf(m_orbitPitch + mouseDeltaY * 0.004f, 0.05f, 1.25f);
        float dist = 5.4f;
        glm::vec3 offset(
            std::sin(m_orbitYaw) * std::cos(m_orbitPitch) * dist,
            std::sin(m_orbitPitch) * dist + 0.9f,
            std::cos(m_orbitYaw) * std::cos(m_orbitPitch) * dist
        );
        glm::vec3 desiredPos = targetPos + offset;
        glm::vec3 desiredLook = targetPos + glm::vec3(0, 1.0f, 0);
        if (bvh) {
            glm::vec3 toCam = desiredPos - desiredLook;
            float len = glm::length(toCam);
            if (len > 0.2f) {
                RayHit hit = bvh->raycast(desiredLook, toCam / len, len);
                if (hit.hit && hit.distance > 0.6f) {
                    desiredPos = desiredLook + (toCam / len) * (hit.distance - 0.35f);
                }
            }
        }
        m_pos = dampVec3(m_pos, desiredPos, 12.0f, dt);
        m_lookAt = dampVec3(m_lookAt, desiredLook, 14.0f, dt);
        m_currentFov = dampf(m_currentFov, baseFovDeg, 8.0f, dt);
        return;
    }

    // Follow / Fisheye Skate-Video modes
    glm::vec3 horizDir = (speed > 2.0f) ? glm::vec3(targetVel.x, 0.0f, targetVel.z)
                                        : glm::vec3(targetForward.x, 0.0f, targetForward.z);
    if (glm::dot(horizDir, horizDir) > 0.01f) {
        m_smoothForward = safeNormalize(dampVec3(m_smoothForward, glm::normalize(horizDir), 4.5f, dt));
    }

    float targetFov = baseFovDeg + speedFrac * 15.0f;
    glm::vec3 desiredPos;
    glm::vec3 desiredLook = targetPos + glm::vec3(0.0f, 1.05f, 0.0f) + m_smoothForward * (1.2f + speedFrac * 1.5f);

    if (m_mode == CameraMode::FisheyeLow) {
        // Classic VX1000 low-angle fisheye skate filming!
        targetFov = clampf(baseFovDeg + 20.0f + speedFrac * 10.0f, 75.0f, 105.0f);
        glm::vec3 right = safeNormalize(glm::cross(m_smoothForward, glm::vec3(0, 1, 0)));
        desiredPos = targetPos - m_smoothForward * 2.65f + right * 0.95f + glm::vec3(0.0f, 0.62f, 0.0f);
        desiredLook = targetPos + glm::vec3(0.0f, 0.85f, 0.0f);
    } else {
        // Dynamic Follow Camera
        float dist = 4.6f + speedFrac * 1.2f + (state == SkaterState::Airborne ? 1.0f : 0.0f);
        float height = 1.95f + (state == SkaterState::Airborne ? 0.65f : 0.0f);
        desiredPos = targetPos - m_smoothForward * dist + glm::vec3(0.0f, height, 0.0f);
    }

    // Camera-vs-world collision raycast (prevents clipping through concrete walls & bowls!)
    if (bvh) {
        glm::vec3 anchor = targetPos + glm::vec3(0.0f, 1.15f, 0.0f);
        glm::vec3 toCam = desiredPos - anchor;
        float camDist = glm::length(toCam);
        if (camDist > 0.25f) {
            RayHit hit = bvh->raycast(anchor, toCam / camDist, camDist);
            if (hit.hit && hit.distance > 0.5f) {
                desiredPos = anchor + (toCam / camDist) * std::max(0.55f, hit.distance - 0.35f);
            }
        }
    }

    if (desiredPos.y < 0.35f) desiredPos.y = 0.35f;

    m_pos = dampVec3(m_pos, desiredPos, 8.5f, dt);
    m_lookAt = dampVec3(m_lookAt, desiredLook, 12.0f, dt);
    m_currentFov = dampf(m_currentFov, targetFov, 6.0f, dt);
}

glm::mat4 CameraController::viewMatrix() const {
    glm::vec3 shakeOffset(0.0f);
    if (m_shakeIntensity > 0.005f) {
        float amp = m_shakeIntensity * m_shakeIntensity * 0.22f;
        shakeOffset = glm::vec3(
            std::sin(m_shakePhase * 1.1f) * amp,
            std::cos(m_shakePhase * 1.7f) * amp,
            std::sin(m_shakePhase * 0.7f) * amp * 0.5f
        );
    }
    return glm::lookAt(m_pos + shakeOffset, m_lookAt + shakeOffset * 0.35f, glm::vec3(0, 1, 0));
}

glm::mat4 CameraController::projMatrix(float aspect) const {
    return glm::perspective(m_currentFov * DEG2RAD, std::max(aspect, 0.1f), 0.15f, 850.0f);
}

} // namespace apex
