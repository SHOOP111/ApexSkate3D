#pragma once

#include "physics/SkatePhysics.hpp"
#include "physics/SpatialBVH.hpp"
#include <glm/glm.hpp>

namespace apex {

enum class CameraMode : int {
    DynamicFollow = 0,
    FisheyeLow = 1,
    Orbit = 2,
    FreeDrone = 3,
    Count
};

class CameraController {
public:
    void reset(const glm::vec3& targetPos, const glm::vec3& forward);
    void update(float dt, const glm::vec3& targetPos, const glm::vec3& targetForward,
                const glm::vec3& targetVel, SkaterState state, float baseFovDeg,
                float mouseDeltaX, float mouseDeltaY, float droneForward, float droneRight, float droneUp,
                const SpatialBVH* bvh = nullptr);

    void addShake(float intensity);

    void cycleMode();
    void setMode(CameraMode m) { m_mode = m; }
    CameraMode mode() const { return m_mode; }
    const char* modeName() const;

    glm::mat4 viewMatrix() const;
    glm::mat4 projMatrix(float aspect) const;
    const glm::vec3& position() const { return m_pos; }
    float currentFov() const { return m_currentFov; }

private:
    CameraMode m_mode = CameraMode::DynamicFollow;
    glm::vec3 m_pos{0.0f, 3.0f, 6.0f};
    glm::vec3 m_lookAt{0.0f, 1.0f, 0.0f};
    glm::vec3 m_smoothForward{0.0f, 0.0f, -1.0f};
    float m_orbitYaw = 0.0f;
    float m_orbitPitch = 0.25f;
    float m_currentFov = 68.0f;
    float m_shakeIntensity = 0.0f;
    float m_shakePhase = 0.0f;
};

} // namespace apex
