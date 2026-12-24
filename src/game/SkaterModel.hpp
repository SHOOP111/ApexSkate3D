#pragma once

#include "render/PBRRenderer.hpp"
#include "game/SkaterPose.hpp"
#include "core/ProfileSave.hpp"
#include <glm/glm.hpp>

namespace apex {

class SkaterModel {
public:
    void initMeshes(PBRRenderer& renderer);
    void submitDrawCalls(PBRRenderer& renderer, const SkaterPoseSnapshot& pose,
                         const SkaterCustomization& custom, float elapsedTime) const;

    static SkaterPoseSnapshot captureFromPhysics(const SkatePhysics& phys, bool apexReady);

private:
    int m_deckMesh = -1;
    int m_truckMesh = -1;
    int m_wheelMesh = -1;
    int m_torsoMesh = -1;
    int m_limbMesh = -1;
    int m_headMesh = -1;
    int m_shoeMesh = -1;
    int m_capBrimMesh = -1;
    int m_shadowDiscMesh = -1;
};

} // namespace apex
