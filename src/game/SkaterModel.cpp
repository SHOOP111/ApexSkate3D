#include "game/SkaterModel.hpp"
#include "core/MathUtils.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>

namespace apex {

void SkaterModel::initMeshes(PBRRenderer& renderer) {
    m_deckMesh    = renderer.uploadMesh(MeshBuilder::createSkateDeck(0.84f, 0.22f, 0.015f), MaterialId::DeckGraphicSunset);
    m_truckMesh   = renderer.uploadMesh(MeshBuilder::createBox({0.19f, 0.045f, 0.055f}), MaterialId::BrushedSteel);
    m_wheelMesh   = renderer.uploadMesh(MeshBuilder::createCylinder(0.032f, 0.032f, 0.036f, 14), MaterialId::SolidColor);
    m_torsoMesh   = renderer.uploadMesh(MeshBuilder::createCapsule(0.16f, 0.56f, 14), MaterialId::SolidColor);
    m_limbMesh    = renderer.uploadMesh(MeshBuilder::createCapsule(0.068f, 0.42f, 10), MaterialId::SolidColor);
    m_headMesh    = renderer.uploadMesh(MeshBuilder::createSphere(0.135f, 12, 16), MaterialId::SolidColor);
    m_shoeMesh       = renderer.uploadMesh(MeshBuilder::createBox({0.11f, 0.07f, 0.25f}), MaterialId::SolidColor);
    m_capBrimMesh    = renderer.uploadMesh(MeshBuilder::createBox({0.18f, 0.025f, 0.14f}), MaterialId::SolidColor);
    m_shadowDiscMesh = renderer.uploadMesh(MeshBuilder::createCylinder(0.45f, 0.45f, 0.008f, 16), MaterialId::SolidColor);
}

SkaterPoseSnapshot SkaterModel::captureFromPhysics(const SkatePhysics& phys, bool apexReady) {
    return SkaterPoseSnapshot::fromPhysics(phys, apexReady);
}

static MaterialId deckMaterialForStyle(DeckStyle style) {
    switch (style) {
        case DeckStyle::SunsetVapor:    return MaterialId::DeckGraphicSunset;
        case DeckStyle::NeonCyberpunk:  return MaterialId::DeckGraphicCyber;
        case DeckStyle::ClassicMaple:   return MaterialId::DeckGraphicMaple;
        case DeckStyle::GoldFoil:       return MaterialId::DeckGraphicGold;
        case DeckStyle::StreetGraffiti: return MaterialId::DeckGraphicGraffiti;
        case DeckStyle::MidnightCarbon: return MaterialId::DeckGraphicCarbon;
        default:                        return MaterialId::DeckGraphicSunset;
    }
}

void SkaterModel::submitDrawCalls(PBRRenderer& renderer, const SkaterPoseSnapshot& pose,
                                  const SkaterCustomization& custom, float elapsedTime) const {
    glm::mat3 basis = basisFromForwardUp(pose.forward, pose.up);
    glm::mat4 root(1.0f);
    root[0] = glm::vec4(basis[0], 0.0f);
    root[1] = glm::vec4(basis[1], 0.0f);
    root[2] = glm::vec4(basis[2], 0.0f);
    root[3] = glm::vec4(pose.position, 1.0f);

    // ------------------------------------------------------------------------
    // 1. Skateboard Transform (with flip trick rotation + manual pitch + lean)
    // ------------------------------------------------------------------------
    glm::mat4 boardMat = root;
    if (pose.state == SkaterState::Manual) {
        float manualPitch = -0.24f + pose.balance * 0.14f;
        boardMat = glm::rotate(boardMat, manualPitch, glm::vec3(1, 0, 0));
    } else if (pose.state == SkaterState::Bailed) {
        boardMat = glm::translate(boardMat, glm::vec3(0.45f, 0.08f, 0.3f));
        boardMat = glm::rotate(boardMat, 2.8f, glm::vec3(0.4f, 0.2f, 1.0f));
    } else {
        boardMat = glm::rotate(boardMat, -pose.leanAngle * 0.45f, glm::vec3(0, 0, 1));
    }

    // Apply local flip trick spin
    boardMat = glm::rotate(boardMat, pose.boardSpinEuler.y, glm::vec3(0, 1, 0));
    boardMat = glm::rotate(boardMat, pose.boardSpinEuler.x, glm::vec3(1, 0, 0));
    boardMat = glm::rotate(boardMat, pose.boardSpinEuler.z, glm::vec3(0, 0, 1));

    // Deck
    DrawCommand deckCmd;
    deckCmd.meshHandle = m_deckMesh;
    deckCmd.model = boardMat;
    deckCmd.materialOverride = deckMaterialForStyle(custom.deckStyle);
    if (pose.apexReady) {
        float pulse = 0.65f + 0.35f * std::sin(elapsedTime * 7.0f);
        deckCmd.emissiveColor = glm::vec3(1.0f, 0.55f, 0.12f);
        deckCmd.emissiveStrength = 1.6f * pulse;
    }
    renderer.submit(deckCmd);

    // Front & Back Trucks + 4 Spinning Wheels
    const float truckZ[2] = {0.24f, -0.24f};
    for (int t = 0; t < 2; ++t) {
        glm::mat4 tMat = glm::translate(boardMat, glm::vec3(0.0f, -0.042f, truckZ[t]));
        tMat = glm::rotate(tMat, (t == 0 ? 1.0f : -1.0f) * pose.leanAngle * 0.35f, glm::vec3(0, 1, 0));
        DrawCommand tCmd;
        tCmd.meshHandle = m_truckMesh;
        tCmd.model = tMat;
        tCmd.tint = custom.truckColor;
        renderer.submit(tCmd);

        for (int side = -1; side <= 1; side += 2) {
            glm::mat4 wMat = glm::translate(tMat, glm::vec3(side * 0.105f, -0.022f, 0.0f));
            wMat = glm::rotate(wMat, HALF_PI, glm::vec3(0, 0, 1));
            wMat = glm::rotate(wMat, pose.wheelSpin, glm::vec3(0, 1, 0));
            DrawCommand wCmd;
            wCmd.meshHandle = m_wheelMesh;
            wCmd.model = wMat;
            wCmd.tint = custom.wheelColor;
            renderer.submit(wCmd);
        }
    }

    // ------------------------------------------------------------------------
    // 2. Articulated 3D Skater Character
    // ------------------------------------------------------------------------
    float stanceSign = (custom.goofyStance ^ pose.switchStance) ? -1.0f : 1.0f;
    glm::mat4 skaterRoot = root;

    if (pose.state == SkaterState::Bailed) {
        float roll = (1.5f - pose.bailTimer) * 4.0f;
        skaterRoot = glm::translate(skaterRoot, glm::vec3(-0.35f, 0.28f, -0.4f));
        skaterRoot = glm::rotate(skaterRoot, HALF_PI, glm::vec3(1, 0, 0));
        skaterRoot = glm::rotate(skaterRoot, roll, glm::vec3(0, 1, 0));
    } else {
        // Sideways skate stance (72 deg) + carving body lean
        skaterRoot = glm::rotate(skaterRoot, -pose.leanAngle * 0.7f, glm::vec3(0, 0, 1));
        skaterRoot = glm::rotate(skaterRoot, stanceSign * 1.22f, glm::vec3(0, 1, 0));
    }

    float crouchDrop = pose.crouchFactor * 0.24f;
    if (pose.state == SkaterState::Airborne) crouchDrop = pose.grabbing ? 0.34f : 0.18f;
    float hipY = 0.86f - crouchDrop;
    float breath = std::sin(elapsedTime * 3.0f) * 0.015f;

    // Torso (Hoodie)
    glm::mat4 torsoMat = glm::translate(skaterRoot, glm::vec3(0.0f, hipY + 0.28f + breath, 0.0f));
    float torsoPitch = pose.crouchFactor * 0.32f + (pose.grabbing ? 0.55f : 0.0f);
    torsoMat = glm::rotate(torsoMat, torsoPitch, glm::vec3(1, 0, 0));
    if (pose.state == SkaterState::Grinding || pose.state == SkaterState::Manual) {
        torsoMat = glm::rotate(torsoMat, pose.balance * 0.45f, glm::vec3(0, 0, 1));
    }
    renderer.submit({m_torsoMesh, torsoMat, MaterialId::SolidColor, custom.hoodieColor});

    // Head + Cap Brim
    glm::mat4 headMat = glm::translate(torsoMat, glm::vec3(0.0f, 0.42f, 0.0f));
    // Turn head toward direction of travel!
    headMat = glm::rotate(headMat, -stanceSign * 1.05f, glm::vec3(0, 1, 0));
    renderer.submit({m_headMesh, headMat, MaterialId::SolidColor, glm::vec3(0.88f, 0.72f, 0.58f)});

    glm::mat4 hatMat = glm::translate(headMat, glm::vec3(0.0f, 0.075f, 0.0f));
    hatMat = glm::scale(hatMat, glm::vec3(1.06f, 0.72f, 1.06f));
    renderer.submit({m_headMesh, hatMat, MaterialId::SolidColor, custom.hatColor});

    glm::mat4 brimMat = glm::translate(headMat, glm::vec3(0.0f, 0.045f, 0.12f));
    renderer.submit({m_capBrimMesh, brimMat, MaterialId::SolidColor, custom.hatColor * 0.85f});

    // Arms (counterbalance dynamically during grinds, grabs, and carving!)
    for (int side = -1; side <= 1; side += 2) {
        float armRaise = 0.42f;
        if (pose.state == SkaterState::Grinding || pose.state == SkaterState::Manual) {
            armRaise = 1.25f + side * pose.balance * 0.4f;
        } else if (pose.grabbing && side == 1) {
            armRaise = -0.35f; // Reach down to grab board!
        } else if (pose.state == SkaterState::Airborne) {
            armRaise = 0.95f;
        }

        glm::mat4 upperArm = glm::translate(torsoMat, glm::vec3(side * 0.22f, 0.20f, 0.0f));
        upperArm = glm::rotate(upperArm, side * armRaise, glm::vec3(0, 0, 1));
        upperArm = glm::translate(upperArm, glm::vec3(0.0f, -0.18f, 0.0f));
        renderer.submit({m_limbMesh, glm::scale(upperArm, {0.82f, 0.88f, 0.82f}), MaterialId::SolidColor, custom.hoodieColor * 0.94f});

        glm::mat4 foreArm = glm::translate(upperArm, glm::vec3(0.0f, -0.22f, 0.0f));
        foreArm = glm::rotate(foreArm, (pose.grabbing && side == 1) ? -0.9f : -0.35f, glm::vec3(1, 0, 0));
        foreArm = glm::translate(foreArm, glm::vec3(0.0f, -0.14f, 0.0f));
        renderer.submit({m_limbMesh, glm::scale(foreArm, {0.72f, 0.78f, 0.72f}), MaterialId::SolidColor, glm::vec3(0.88f, 0.72f, 0.58f)});
    }

    // Legs & Skate Shoes (with animated pushing kick!)
    for (int leg = -1; leg <= 1; leg += 2) {
        bool isBackFoot = (leg == -1);
        float pushKick = (isBackFoot && pose.state == SkaterState::Grounded && pose.pushPhase > 0.01f)
                         ? std::sin(pose.pushPhase) * 0.55f : 0.0f;
        float kneeBend = crouchDrop * 2.2f + (pose.state == SkaterState::Airborne ? 0.55f : 0.12f);

        glm::mat4 thigh = glm::translate(skaterRoot, glm::vec3(leg * 0.13f, hipY, 0.0f));
        thigh = glm::rotate(thigh, -kneeBend + pushKick, glm::vec3(1, 0, 0));
        thigh = glm::rotate(thigh, leg * 0.18f, glm::vec3(0, 0, 1));
        thigh = glm::translate(thigh, glm::vec3(0.0f, -0.20f, 0.0f));
        renderer.submit({m_limbMesh, glm::scale(thigh, {1.12f, 1.0f, 1.12f}), MaterialId::SolidColor, custom.pantsColor});

        glm::mat4 shin = glm::translate(thigh, glm::vec3(0.0f, -0.22f, 0.0f));
        shin = glm::rotate(shin, kneeBend * 1.5f - pushKick * 0.5f, glm::vec3(1, 0, 0));
        shin = glm::translate(shin, glm::vec3(0.0f, -0.20f, 0.0f));
        renderer.submit({m_limbMesh, glm::scale(shin, {0.95f, 0.96f, 0.95f}), MaterialId::SolidColor, custom.pantsColor * 0.92f});

        glm::mat4 shoe = glm::translate(shin, glm::vec3(0.0f, -0.22f, 0.05f));
        renderer.submit({m_shoeMesh, shoe, MaterialId::SolidColor, custom.shoeColor});
    }

    // ------------------------------------------------------------------------
    // 3. Projected Ground Landing Shadow Disc (helps judge exact landing spot!)
    // ------------------------------------------------------------------------
    if (pose.hasGroundShadow && pose.state == SkaterState::Airborne) {
        float hAbove = std::max(0.0f, pose.position.y - pose.groundShadowY);
        float scale = clampf(1.0f - hAbove * 0.04f, 0.35f, 1.0f);
        glm::mat4 shMat = glm::translate(glm::mat4(1.0f), glm::vec3(pose.position.x, pose.groundShadowY, pose.position.z));
        shMat = glm::scale(shMat, glm::vec3(scale, 1.0f, scale * 1.35f));
        DrawCommand shCmd;
        shCmd.meshHandle = m_shadowDiscMesh;
        shCmd.model = shMat;
        shCmd.tint = glm::vec3(0.05f, 0.05f, 0.06f);
        shCmd.castShadow = false;
        renderer.submit(shCmd);
    }
}

} // namespace apex
