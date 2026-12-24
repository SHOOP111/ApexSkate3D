#include "physics/SkatePhysics.hpp"
#include "core/MathUtils.hpp"
#include <cmath>
#include <algorithm>

namespace apex {

static constexpr float kGravity = 23.5f;
static constexpr float kMaxFlatPushSpeed = 16.5f;
static constexpr float kMaxDownhillSpeed = 42.0f;
static constexpr float kBaseOllieImpulse = 9.4f;
static constexpr float kBoardHeightOffset = 0.11f;

void SkatePhysics::reset(const glm::vec3& spawnPos, float yawRad) {
    m_state = SkaterState::Grounded;
    m_position = spawnPos;
    m_velocity = glm::vec3(0.0f);
    m_forward = glm::vec3(std::sin(yawRad), 0.0f, -std::cos(yawRad));
    m_up = glm::vec3(0.0f, 1.0f, 0.0f);
    m_ollieCharge = 0.0f;
    m_ollieBufferTimer = 0.0f;
    m_coyoteTimer = 0.0f;
    m_crouchFactor = 0.0f;
    m_leanAngle = 0.0f;
    m_pushPhase = 0.0f;
    m_wheelSpin = 0.0f;
    m_balance = 0.0f;
    m_balanceVel = 0.0f;
    m_airTime = 0.0f;
    m_launchY = spawnPos.y;
    m_peakAirHeight = 0.0f;
    m_airSpinAccumDeg = 0.0f;
    m_flipAnimTimer = 0.0f;
    m_boardSpinRate = glm::vec3(0.0f);
    m_boardSpinEuler = glm::vec3(0.0f);
    m_grabActive = false;
    m_powersliding = false;
    m_bailTimer = 0.0f;
    m_railCooldown = 0.0f;
    m_wallrideCooldown = 0.0f;
    m_speedPadCooldown = 0.0f;
    m_revertWindow = 0.0f;
    m_railIdx = -1;
    m_currentGrindDist = 0.0f;
    m_grindBoardYaw = 0.0f;
    m_grindBoardRoll = 0.0f;
    m_grindGraceTimer = 0.0f;
    m_grindSwitchCooldown = 0.0f;
    m_wallNormal = glm::vec3(0.0f, 0.0f, 1.0f);
    m_wallrideTimer = 0.0f;
    m_activeGapStartIdx = -1;
    m_activeGapReverse = false;
    m_activeGapTimer = 0.0f;
    m_groundShadowY = spawnPos.y;
    m_hasGroundShadow = true;
}

void SkatePhysics::resolveWalls(glm::vec3& pos, glm::vec3& vel, float probeHeight, float radius, const SpatialBVH& bvh) {
    SphereHit hits[4];
    int count = bvh.querySphereMulti(pos + glm::vec3(0.0f, probeHeight, 0.0f), radius, hits, 4);
    for (int i = 0; i < count; ++i) {
        if (hits[i].normal.y < 0.45f) {
            float intoWall = glm::dot(vel, hits[i].normal);
            if (intoWall < 0.0f) {
                vel -= hits[i].normal * intoWall * 1.12f;
            }
            pos += hits[i].normal * (hits[i].penetration + 0.015f);
        }
    }
}

PhysicsEvents SkatePhysics::step(float dt, const SkateInput& input, const SpatialBVH& bvh,
                                 const std::vector<GrindRail>& rails,
                                 const std::vector<GapTrigger>& gaps,
                                 const std::vector<SpeedPad>& speedPads,
                                 TrickSystem& tricks) {
    PhysicsEvents ev;
    if (!std::isfinite(dt) || dt <= 0.0f) return ev;
    dt = clampf(dt, 0.001f, 0.04f);

    glm::vec3 prevPos = m_position;

    if (m_railCooldown > 0.0f) m_railCooldown = std::max(0.0f, m_railCooldown - dt);
    if (m_wallrideCooldown > 0.0f) m_wallrideCooldown = std::max(0.0f, m_wallrideCooldown - dt);
    if (m_speedPadCooldown > 0.0f) m_speedPadCooldown = std::max(0.0f, m_speedPadCooldown - dt);
    if (m_revertWindow > 0.0f) m_revertWindow = std::max(0.0f, m_revertWindow - dt);
    if (m_ollieBufferTimer > 0.0f) m_ollieBufferTimer = std::max(0.0f, m_ollieBufferTimer - dt);
    if (m_coyoteTimer > 0.0f) m_coyoteTimer = std::max(0.0f, m_coyoteTimer - dt);
    if (m_grindGraceTimer > 0.0f) m_grindGraceTimer = std::max(0.0f, m_grindGraceTimer - dt);
    if (m_grindSwitchCooldown > 0.0f) m_grindSwitchCooldown = std::max(0.0f, m_grindSwitchCooldown - dt);

    if (m_activeGapTimer > 0.0f) {
        m_activeGapTimer -= dt;
        if (m_activeGapTimer <= 0.0f) m_activeGapStartIdx = -1;
    }

    if (input.ollieReleased && m_state == SkaterState::Airborne) {
        m_ollieBufferTimer = 0.13f;
    }

    switch (m_state) {
        case SkaterState::Grounded:
            stepGrounded(dt, input, bvh, tricks, ev);
            break;
        case SkaterState::Airborne:
            stepAirborne(dt, input, bvh, rails, tricks, ev);
            break;
        case SkaterState::Grinding:
            stepGrinding(dt, input, rails, tricks, ev);
            break;
        case SkaterState::Manual:
            stepManual(dt, input, bvh, tricks, ev);
            break;
        case SkaterState::Wallride:
            stepWallride(dt, input, bvh, tricks, ev);
            break;
        case SkaterState::Bailed:
            stepBailed(dt, bvh);
            break;
    }

    if (m_state != SkaterState::Bailed) {
        checkGapsAndPads(gaps, speedPads, tricks, ev);
    }

    // Track distance traveled for career telemetry
    ev.stepDistance = glm::distance(prevPos, m_position);
    if (!std::isfinite(ev.stepDistance) || ev.stepDistance > 20.0f) {
        ev.stepDistance = 0.0f;
    }

    // Wheel rotation proportional to speed
    float spd = speed();
    if (m_state == SkaterState::Grounded || m_state == SkaterState::Manual || m_state == SkaterState::Wallride) {
        m_wheelSpin += (spd / 0.032f) * dt;
    }

    // World bounds soft clamp (600m x 600m open city)
    constexpr float kWorldHalf = 292.0f;
    if (std::abs(m_position.x) > kWorldHalf) {
        m_position.x = clampf(m_position.x, -kWorldHalf, kWorldHalf);
        m_velocity.x *= -0.5f;
    }
    if (std::abs(m_position.z) > kWorldHalf) {
        m_position.z = clampf(m_position.z, -kWorldHalf, kWorldHalf);
        m_velocity.z *= -0.5f;
    }
    if (m_position.y < -15.0f || !isFiniteVec3(m_position)) {
        m_position = glm::vec3(0.0f, 2.0f, 0.0f);
        m_velocity = glm::vec3(0.0f);
        m_state = SkaterState::Airborne;
    }

    // Update ground shadow projection for airborne landing clarity
    if (m_state == SkaterState::Airborne || m_state == SkaterState::Grinding || m_state == SkaterState::Wallride) {
        RayHit sh = bvh.raycast(m_position + glm::vec3(0.0f, 0.2f, 0.0f), glm::vec3(0.0f, -1.0f, 0.0f), 35.0f);
        m_hasGroundShadow = sh.hit;
        if (sh.hit) m_groundShadowY = sh.point.y + 0.02f;
    } else {
        m_hasGroundShadow = true;
        m_groundShadowY = m_position.y - kBoardHeightOffset + 0.02f;
    }

    return ev;
}

void SkatePhysics::triggerOllie(float popMultiplier, TrickSystem& tricks, PhysicsEvents& ev) {
    float apexBoost = tricks.isApexReady() ? 1.18f : 1.0f;
    float impulse = kBaseOllieImpulse * popMultiplier * apexBoost;

    // Launch along blend of world up and surface normal so vert ramps launch smoothly upward!
    glm::vec3 launchDir = safeNormalize(glm::mix(m_up, glm::vec3(0, 1, 0), 0.55f));
    m_velocity += launchDir * impulse;
    m_position += m_up * 0.14f;
    m_state = SkaterState::Airborne;
    m_airTime = 0.0f;
    m_launchY = m_position.y;
    m_peakAirHeight = 0.0f;
    m_airSpinAccumDeg = 0.0f;
    m_ollieCharge = 0.0f;
    m_ollieBufferTimer = 0.0f;
    m_coyoteTimer = 0.0f;
    m_crouchFactor = 0.0f;
    m_grabActive = false;
    m_powersliding = false;
    m_boardSpinEuler = glm::vec3(0.0f);
    m_boardSpinRate = glm::vec3(0.0f);
    m_flipAnimTimer = 0.0f;
    ev.didOllie = true;
}

void SkatePhysics::stepGrounded(float dt, const SkateInput& in, const SpatialBVH& bvh, TrickSystem& tricks, PhysicsEvents& ev) {
    // Bank combo if revert window expired and we are rolling normally
    if (tricks.hasActiveCombo() && m_revertWindow <= 0.0f) {
        tricks.bankCombo(true);
    }

    // Revert right after landing to keep combo alive!
    if (in.revertPressed && m_revertWindow > 0.0f) {
        m_forward = -m_forward;
        m_switchStance = !m_switchStance;
        tricks.addTrick("Revert", 350, TrickCategory::Manual, m_switchStance);
        m_revertWindow = 0.55f;
        ev.emitPowerslide = true;
    }

    // Manual entry
    if (in.manualPressed && speed() > 2.0f) {
        m_state = SkaterState::Manual;
        m_balance = 0.0f;
        m_balanceVel = 0.12f;
        bool nose = (in.throttle > 0.2f);
        tricks.addTrick(nose ? "Nose Manual" : "Manual", 300, TrickCategory::Manual, m_switchStance);
        return;
    }

    // Ollie crouch charge (also consume buffered ollie!)
    if (in.ollieHeld) {
        m_ollieCharge = clampf(m_ollieCharge + dt * 2.2f, 0.0f, 1.0f);
        m_crouchFactor = dampf(m_crouchFactor, 1.0f, 14.0f, dt);
    } else {
        m_crouchFactor = dampf(m_crouchFactor, 0.0f, 12.0f, dt);
    }
    if (in.ollieReleased || m_ollieBufferTimer > 0.0f) {
        float pop = 0.85f + 0.35f * m_ollieCharge;
        triggerOllie(pop, tricks, ev);
        return;
    }

    // Steering & carving
    float spd = speed();
    float turnRate = lerpf(2.8f, 1.55f, clampf(spd / 22.0f, 0.0f, 1.0f));
    m_powersliding = in.powerslideHeld && spd > 5.0f;
    if (m_powersliding) {
        turnRate *= 1.65f;
        ev.emitPowerslide = true;
    }

    float yawDelta = -in.steer * turnRate * dt;
    glm::quat yawQ = glm::angleAxis(yawDelta, m_up);
    m_forward = safeNormalize(projectOntoPlane(yawQ * m_forward, m_up), m_forward);
    m_leanAngle = dampf(m_leanAngle, in.steer * clampf(spd / 12.0f, 0.2f, 1.0f) * 0.45f, 10.0f, dt);

    // Project velocity along new forward (carving grip vs powerslide drift)
    float grip = m_powersliding ? 2.5f : 11.0f;
    glm::vec3 desiredVel = m_forward * glm::dot(m_velocity, m_forward);
    m_velocity = glm::mix(m_velocity, desiredVel, clampf(grip * dt, 0.0f, 1.0f));

    // Pushing & braking
    float forwardSpeed = glm::dot(m_velocity, m_forward);
    if (in.throttle > 0.1f && !m_powersliding) {
        if (forwardSpeed < kMaxFlatPushSpeed) {
            float accel = (forwardSpeed < 6.0f) ? 16.5f : 10.5f;
            if (tricks.isApexReady()) accel *= 1.15f;
            m_velocity += m_forward * (accel * in.throttle * dt);
        }
        m_pushPhase += dt * 7.5f;
    } else if (in.throttle < -0.1f) {
        float brake = 14.0f * (-in.throttle) * dt;
        if (forwardSpeed > 0.5f) {
            m_velocity -= m_forward * std::min(brake, forwardSpeed);
        } else {
            m_velocity += m_forward * (in.throttle * 6.5f * dt);
        }
    } else {
        m_pushPhase = dampf(m_pushPhase, 0.0f, 6.0f, dt);
    }

    // Pumping on curved transitions! Crouching while climbing/descending curved slope adds speed
    if (m_up.y < 0.94f && m_crouchFactor > 0.35f) {
        m_velocity += m_forward * (6.2f * dt);
    }

    // Slope gravity projection along surface tangent
    glm::vec3 grav(0.0f, -kGravity, 0.0f);
    glm::vec3 slopeGrav = projectOntoPlane(grav, m_up);
    m_velocity += slopeGrav * dt;

    // Rolling resistance / powerslide friction
    float friction = m_powersliding ? 4.8f : ((m_surfaceType == 4) ? 2.8f : 0.24f);
    m_velocity *= std::max(0.0f, 1.0f - friction * dt);

    // Clamp top speed
    float newSpd = speed();
    if (newSpd > kMaxDownhillSpeed) {
        m_velocity *= (kMaxDownhillSpeed / newSpd);
    }

    // Advance position & resolve steep walls (multi-contact for clean corners)
    glm::vec3 nextPos = m_position + m_velocity * dt;
    resolveWalls(nextPos, m_velocity, 0.55f, 0.38f, bvh);

    // Downward ground raycast from slightly above board along -m_up
    glm::vec3 probeOrigin = nextPos + m_up * 0.65f;
    RayHit hit = bvh.raycast(probeOrigin, -m_up, 1.45f);
    if (!hit.hit) {
        // Fallback straight-down raycast
        hit = bvh.raycast(nextPos + glm::vec3(0, 0.85f, 0), glm::vec3(0, -1, 0), 1.65f);
    }

    if (hit.hit && hit.normal.y > 0.12f) {
        // Check if launching off a steep vert lip at high upward speed
        bool steepLipLaunch = (m_up.y < 0.55f && hit.normal.y > 0.90f && m_velocity.y > 4.5f);
        if (steepLipLaunch) {
            m_position = nextPos;
            m_state = SkaterState::Airborne;
            m_airTime = 0.0f;
            m_launchY = m_position.y;
            m_peakAirHeight = 0.0f;
            m_airSpinAccumDeg = 0.0f;
            m_coyoteTimer = 0.10f;
            return;
        }

        m_position = hit.point + hit.normal * kBoardHeightOffset;
        m_up = safeNormalize(glm::mix(m_up, hit.normal, clampf(16.0f * dt, 0.0f, 1.0f)));
        m_forward = safeNormalize(projectOntoPlane(m_forward, m_up), m_forward);
        // Project velocity onto surface plane so we smoothly ride transitions without losing speed
        float vMag = glm::length(m_velocity);
        glm::vec3 projV = projectOntoPlane(m_velocity, m_up);
        if (glm::length(projV) > 0.05f) {
            m_velocity = glm::normalize(projV) * vMag;
        }
        m_surfaceType = hit.surfaceType;
    } else {
        // Rolled off a ledge / kicker / mega-ramp!
        m_position = nextPos;
        m_state = SkaterState::Airborne;
        m_airTime = 0.0f;
        m_launchY = m_position.y;
        m_peakAirHeight = 0.0f;
        m_airSpinAccumDeg = 0.0f;
        m_coyoteTimer = 0.10f; // Allow brief coyote-time ollie right after rolling off a ledge
    }
}

void SkatePhysics::stepAirborne(float dt, const SkateInput& in, const SpatialBVH& bvh,
                                const std::vector<GrindRail>& rails, TrickSystem& tricks, PhysicsEvents& ev) {
    // Coyote-time ollie if player just rolled off a ledge
    if (m_coyoteTimer > 0.0f && in.ollieReleased) {
        float pop = 0.85f + 0.35f * m_ollieCharge;
        triggerOllie(pop, tricks, ev);
        return;
    }

    m_airTime += dt;
    m_peakAirHeight = std::max(m_peakAirHeight, m_position.y - m_launchY);

    // Smoothly align up vector toward world up while airborne
    m_up = safeNormalize(glm::mix(m_up, glm::vec3(0, 1, 0), clampf(5.5f * dt, 0.0f, 1.0f)));

    // Air spin control (steer or dedicated spin buttons)
    float spinInput = in.steer;
    if (in.spinLeft) spinInput = -1.25f;
    if (in.spinRight) spinInput = 1.25f;
    if (std::abs(spinInput) > 0.05f) {
        float spinRateDeg = (tricks.isApexReady() ? 420.0f : 340.0f) * (-spinInput);
        float dDeg = spinRateDeg * dt;
        m_airSpinAccumDeg += dDeg;
        glm::quat q = glm::angleAxis(dDeg * DEG2RAD, glm::vec3(0, 1, 0));
        m_forward = safeNormalize(q * m_forward);
    }

    // Flip tricks
    if (in.flipPressed && m_flipAnimTimer <= 0.0f) {
        int dx = (in.steer < -0.25f) ? -1 : ((in.steer > 0.25f) ? 1 : 0);
        int dz = (in.throttle > 0.25f) ? 1 : ((in.throttle < -0.25f) ? -1 : 0);
        TrickEntry t = TrickSystem::lookupFlipTrick(dx, dz, tricks.isApexReady());
        tricks.addTrick(t.name, t.basePoints, t.category, m_switchStance, t.isSpecial);
        m_flipAnimDuration = t.isSpecial ? 0.52f : 0.36f;
        m_flipAnimTimer = m_flipAnimDuration;
        // Choose board spin axes for visual flair
        m_boardSpinRate = glm::vec3(
            (dz != 0) ? (TWO_PI / m_flipAnimDuration) : 0.0f,
            (dx != 0 && dz < 0) ? (TWO_PI / m_flipAnimDuration) : 0.0f,
            (dx != 0 || dz == 0) ? (TWO_PI / m_flipAnimDuration * (dx >= 0 ? 1.0f : -1.0f)) : 0.0f
        );
        ev.didFlip = true;
    }

    if (m_flipAnimTimer > 0.0f) {
        m_flipAnimTimer -= dt;
        m_boardSpinEuler += m_boardSpinRate * dt;
        if (m_flipAnimTimer <= 0.0f) {
            m_flipAnimTimer = 0.0f;
            m_boardSpinEuler = glm::vec3(0.0f);
        }
    }

    // Grab tricks
    if (in.grabHeld && m_flipAnimTimer <= 0.0f) {
        if (!m_grabActive) {
            int dx = (in.steer < -0.25f) ? -1 : ((in.steer > 0.25f) ? 1 : 0);
            int dz = (in.throttle > 0.25f) ? 1 : ((in.throttle < -0.25f) ? -1 : 0);
            TrickEntry t = TrickSystem::lookupGrabTrick(dx, dz, tricks.isApexReady());
            tricks.addTrick(t.name, t.basePoints, t.category, m_switchStance, t.isSpecial);
            m_grabActive = true;
        }
        tricks.addContinuousPoints(350.0f, dt);
    } else {
        m_grabActive = false;
    }

    // Gravity integration (remember prevPos for swept landing raycast)
    glm::vec3 prevPos = m_position;
    m_velocity.y -= kGravity * dt;
    m_position += m_velocity * dt;

    // Try snapping to a nearby grind rail when pressing grind
    if (in.grindPressed && m_railCooldown <= 0.0f) {
        if (trySnapToRail(rails, in, tricks, ev)) {
            return;
        }
    }

    // Swept ground landing check (eliminates high-speed mega-ramp / vert tunneling!)
    if (m_velocity.y <= 0.5f) {
        float dropDist = std::max(0.0f, prevPos.y - m_position.y);
        float probeLen = 0.72f + dropDist;
        glm::vec3 rayStart = glm::vec3(m_position.x, prevPos.y + 0.45f, m_position.z);
        RayHit hit = bvh.raycast(rayStart, glm::vec3(0, -1, 0), probeLen);
        if (hit.hit && hit.normal.y > 0.14f) {
            float impactSpeed = std::abs(m_velocity.y);
            // Apply spin bonus if player rotated >= 150 degrees
            int absSpin = static_cast<int>(std::abs(m_airSpinAccumDeg) + 35.0f);
            if (absSpin >= 180) {
                tricks.applyAirSpinBonus(absSpin, m_airSpinAccumDeg > 0.0f);
            }
            // Apply big air height bonus on huge jumps
            if (m_peakAirHeight >= 4.5f) {
                tricks.applyAirHeightBonus(m_peakAirHeight);
            }

            // Bail if still mid-flip or mid-grab on hard landing!
            bool midFlipBail = (m_flipAnimTimer > 0.12f);
            bool grabBail = (m_grabActive && impactSpeed > 7.0f);

            m_position = hit.point + hit.normal * kBoardHeightOffset;
            m_up = hit.normal;
            m_surfaceType = hit.surfaceType;

            if (midFlipBail || grabBail) {
                m_state = SkaterState::Bailed;
                m_bailTimer = 1.45f;
                m_velocity *= 0.45f;
                m_boardSpinEuler = glm::vec3(0.0f);
                m_flipAnimTimer = 0.0f;
                m_grabActive = false;
                m_peakAirHeight = 0.0f;
                m_currentGrindDist = 0.0f;
                tricks.bailCombo();
                ev.didBail = true;
                return;
            }

            // Clean landing! Project velocity onto landing slope (preserving vert drop-in speed!)
            glm::vec3 projV = projectOntoPlane(m_velocity, m_up);
            if (hit.normal.y < 0.85f && impactSpeed > 4.0f) {
                // Smooth vert transition catch converts vertical drop speed into down-ramp velocity!
                float preservedSpeed = std::max(glm::length(projV), glm::length(m_velocity) * 0.88f);
                if (glm::length(projV) > 0.2f) {
                    projV = glm::normalize(projV) * std::min(preservedSpeed, kMaxDownhillSpeed);
                }
            }
            if (glm::length(projV) > 0.5f) {
                m_velocity = projV;
                glm::vec3 velDir = glm::normalize(projV);
                if (glm::dot(velDir, m_forward) < 0.0f) {
                    m_forward = velDir;
                    m_switchStance = !m_switchStance;
                } else {
                    m_forward = safeNormalize(glm::mix(m_forward, velDir, 0.55f));
                }
            } else {
                m_velocity = projV;
            }

            m_boardSpinEuler = glm::vec3(0.0f);
            m_flipAnimTimer = 0.0f;
            m_grabActive = false;
            ev.didLand = true;
            ev.landingImpactSpeed = impactSpeed;

            // Chain directly into a Manual if player pressed manual on landing!
            if (in.manualPressed && speed() > 2.0f) {
                m_state = SkaterState::Manual;
                m_balance = 0.0f;
                m_balanceVel = 0.15f;
                tricks.addTrick("Manual", 300, TrickCategory::Manual, m_switchStance);
            } else {
                m_state = SkaterState::Grounded;
                m_revertWindow = (m_airTime > 0.35f || tricks.hasActiveCombo()) ? 0.40f : 0.0f;
                if (m_revertWindow <= 0.0f && tricks.hasActiveCombo()) {
                    tricks.bankCombo(true);
                }
            }
            return;
        }
    }

    // Air wall contact -> Wallride if grazing a vertical wall at speed, otherwise bounce cleanly!
    SphereHit wallHit = bvh.querySphere(m_position + glm::vec3(0, 0.5f, 0), 0.42f);
    if (wallHit.hit && std::abs(wallHit.normal.y) < 0.25f) {
        glm::vec3 horizVel(m_velocity.x, 0.0f, m_velocity.z);
        float horizSpd = glm::length(horizVel);
        float grazingCos = (horizSpd > 0.5f) ? std::abs(glm::dot(horizVel / horizSpd, wallHit.normal)) : 1.0f;

        if (m_wallrideCooldown <= 0.0f && horizSpd > 6.5f && grazingCos < 0.72f && m_airTime > 0.08f && m_flipAnimTimer <= 0.0f) {
            // Engage Wallride!
            m_state = SkaterState::Wallride;
            m_wallNormal = safeNormalize(glm::vec3(wallHit.normal.x, 0.0f, wallHit.normal.z));
            m_wallrideTimer = 1.15f;
            m_position = wallHit.point + m_wallNormal * 0.26f;
            glm::vec3 wallTangent = safeNormalize(projectOntoPlane(horizVel, m_wallNormal), m_forward);
            m_forward = wallTangent;
            m_up = safeNormalize(glm::mix(glm::vec3(0, 1, 0), m_wallNormal, 0.72f));
            m_velocity = wallTangent * std::max(horizSpd, 9.5f) + glm::vec3(0.0f, std::max(m_velocity.y * 0.4f, 2.2f), 0.0f);
            m_grabActive = false;
            m_boardSpinEuler = glm::vec3(0.0f);
            tricks.addTrick("Wallride", 650, TrickCategory::Grind, m_switchStance);
            ev.didStartWallride = true;
            return;
        }

        // Standard multi-contact air wall bounce
        resolveWalls(m_position, m_velocity, 0.5f, 0.42f, bvh);
    }
}

void SkatePhysics::stepWallride(float dt, const SkateInput& in, const SpatialBVH& bvh,
                                TrickSystem& tricks, PhysicsEvents& ev) {
    m_wallrideTimer -= dt;

    // Wallie pop-off!
    if (in.ollieReleased || in.ollieHeld) {
        m_wallrideCooldown = 0.45f;
        m_velocity += m_wallNormal * 5.2f + glm::vec3(0.0f, 7.6f, 0.0f);
        m_up = glm::vec3(0, 1, 0);
        m_state = SkaterState::Airborne;
        m_airTime = 0.0f;
        m_launchY = m_position.y;
        m_airSpinAccumDeg = 0.0f;
        tricks.addTrick("Wallie", 550, TrickCategory::Air, m_switchStance);
        ev.didOllie = true;
        return;
    }

    // Reduced gravity along the wall
    m_velocity.y -= kGravity * 0.38f * dt;
    m_position += m_velocity * dt;

    // Probe wall to verify it's still behind us
    RayHit wallProbe = bvh.raycast(m_position + m_wallNormal * 0.25f, -m_wallNormal, 0.85f);
    if (!wallProbe.hit || std::abs(wallProbe.normal.y) > 0.35f || m_wallrideTimer <= 0.0f || speed() < 4.0f) {
        m_wallrideCooldown = 0.4f;
        m_up = glm::vec3(0, 1, 0);
        m_state = SkaterState::Airborne;
        return;
    }

    m_wallNormal = safeNormalize(glm::vec3(wallProbe.normal.x, 0.0f, wallProbe.normal.z), m_wallNormal);
    m_position = wallProbe.point + m_wallNormal * 0.26f;
    m_up = safeNormalize(glm::mix(glm::vec3(0, 1, 0), m_wallNormal, 0.72f));
    m_forward = safeNormalize(projectOntoPlane(m_velocity, m_wallNormal), m_forward);
    tricks.addContinuousPoints(380.0f, dt);

    // Check if wallride descended onto ground
    RayHit groundHit = bvh.raycast(m_position + glm::vec3(0, 0.25f, 0), glm::vec3(0, -1, 0), 0.45f);
    if (groundHit.hit && groundHit.normal.y > 0.5f && m_velocity.y <= 0.0f) {
        m_position = groundHit.point + groundHit.normal * kBoardHeightOffset;
        m_up = groundHit.normal;
        m_velocity = projectOntoPlane(m_velocity, m_up);
        m_state = SkaterState::Grounded;
        m_revertWindow = 0.35f;
        ev.didLand = true;
        ev.landingImpactSpeed = std::abs(m_velocity.y);
    }
}

bool SkatePhysics::trySnapToRail(const std::vector<GrindRail>& rails, const SkateInput& in, TrickSystem& tricks, PhysicsEvents& ev) {
    float bestDist = 1.65f;
    int bestRail = -1;
    int bestSeg = 0;
    float bestT = 0.0f;
    glm::vec3 bestPt(0.0f);

    for (size_t r = 0; r < rails.size(); ++r) {
        const auto& pts = rails[r].points;
        if (pts.size() < 2) continue;
        for (size_t s = 0; s + 1 < pts.size(); ++s) {
            glm::vec3 c;
            float t = closestPointOnSegment(m_position, pts[s], pts[s + 1], c);
            float d = glm::length(m_position - c);
            if (d < bestDist) {
                bestDist = d;
                bestRail = static_cast<int>(r);
                bestSeg = static_cast<int>(s);
                bestT = t;
                bestPt = c;
            }
        }
    }

    if (bestRail < 0) return false;

    const auto& pts = rails[bestRail].points;
    glm::vec3 segDir = safeNormalize(pts[bestSeg + 1] - pts[bestSeg]);
    glm::vec3 horizVel(m_velocity.x, 0.0f, m_velocity.z);
    float velDot = glm::dot(horizVel, segDir);
    m_railDir = (velDot >= 0.0f) ? 1.0f : -1.0f;
    glm::vec3 travelDir = segDir * m_railDir;

    float approachCos = (glm::length(horizVel) > 0.5f) ? glm::dot(glm::normalize(horizVel), travelDir) : 1.0f;
    int dx = (in.steer < -0.25f) ? -1 : ((in.steer > 0.25f) ? 1 : 0);
    int dz = (in.throttle > 0.25f) ? 1 : ((in.throttle < -0.25f) ? -1 : 0);

    TrickEntry grind = TrickSystem::lookupGrindTrick(dx, dz, approachCos, tricks.isApexReady());
    tricks.addTrick(grind.name, grind.basePoints, grind.category, m_switchStance, grind.isSpecial);

    m_railIdx = bestRail;
    m_railSeg = bestSeg;
    m_railT = bestT;
    m_grindSpeed = clampf(std::max(glm::length(horizVel), 9.5f), 8.5f, 26.0f);
    m_currentGrindDist = 0.0f;
    m_balance = 0.0f;
    m_balanceVel = (dx != 0) ? (dx * 0.25f) : 0.18f;
    m_grindBoardYaw = (std::abs(approachCos) < 0.45f) ? HALF_PI : 0.0f;
    m_grindBoardRoll = (grind.name == "Darkslide") ? PI : 0.0f;
    m_grindGraceTimer = 0.10f;
    m_grindSwitchCooldown = 0.35f;
    m_position = bestPt + glm::vec3(0.0f, kBoardHeightOffset, 0.0f);
    m_forward = travelDir;
    m_up = glm::vec3(0, 1, 0);
    m_velocity = travelDir * m_grindSpeed;
    m_boardSpinEuler = glm::vec3(0.0f, m_grindBoardYaw, m_grindBoardRoll);
    m_flipAnimTimer = 0.0f;
    m_grabActive = false;
    m_state = SkaterState::Grinding;
    ev.didStartGrind = true;
    return true;
}

void SkatePhysics::stepGrinding(float dt, const SkateInput& in, const std::vector<GrindRail>& rails,
                                TrickSystem& tricks, PhysicsEvents& ev) {
    if (m_railIdx < 0 || m_railIdx >= static_cast<int>(rails.size()) || rails[m_railIdx].points.size() < 2) {
        m_state = SkaterState::Airborne;
        return;
    }

    // Ollie off the rail (after tiny grace period so holding Space during snap doesn't instantly pop off)
    if (in.ollieReleased || (in.ollieHeld && m_grindGraceTimer <= 0.0f)) {
        m_railCooldown = 0.28f;
        m_boardSpinEuler = glm::vec3(0.0f);
        // Slight lateral pop if steering
        glm::vec3 right = safeNormalize(glm::cross(m_forward, glm::vec3(0, 1, 0)));
        m_velocity += right * (in.steer * 3.5f);
        triggerOllie(1.05f, tricks, ev);
        return;
    }

    // Mid-rail grind trick switch (press J/Flip while grinding!)
    if (in.flipPressed && m_grindSwitchCooldown <= 0.0f) {
        int dx = (in.steer < -0.25f) ? -1 : ((in.steer > 0.25f) ? 1 : 0);
        int dz = (in.throttle > 0.25f) ? 1 : ((in.throttle < -0.25f) ? -1 : 0);
        float synthCos = (m_grindBoardYaw > 0.5f) ? 1.0f : 0.0f; // Alternate between grind & slide!
        TrickEntry sw = TrickSystem::lookupGrindTrick(dx, dz, synthCos, tricks.isApexReady());
        tricks.addTrick(sw.name, sw.basePoints, sw.category, m_switchStance, sw.isSpecial);
        m_grindBoardYaw = (synthCos < 0.45f) ? HALF_PI : 0.0f;
        m_grindBoardRoll = (sw.name == "Darkslide") ? PI : 0.0f;
        m_boardSpinEuler = glm::vec3(0.0f, m_grindBoardYaw, m_grindBoardRoll);
        m_grindSwitchCooldown = 0.40f;
        ev.didSwitchGrind = true;
    }

    // Balance physics (player counter-steers to keep balance near 0)
    float wobbleAccel = m_balance * 2.1f + std::sin(m_currentGrindDist * 1.4f) * 0.45f;
    m_balanceVel += (wobbleAccel + in.steer * 4.2f) * dt;
    m_balanceVel *= std::max(0.0f, 1.0f - 1.8f * dt);
    m_balance += m_balanceVel * dt;

    if (std::abs(m_balance) >= 1.0f) {
        m_state = SkaterState::Bailed;
        m_bailTimer = 1.4f;
        m_railCooldown = 0.6f;
        m_boardSpinEuler = glm::vec3(0.0f);
        m_currentGrindDist = 0.0f;
        tricks.bailCombo();
        ev.didBail = true;
        return;
    }

    const auto& pts = rails[m_railIdx].points;
    int numSegs = static_cast<int>(pts.size()) - 1;
    bool isClosedLoop = (numSegs >= 3 && glm::distance(pts.front(), pts.back()) < 0.20f);
    m_railSeg = std::clamp(m_railSeg, 0, numSegs - 1);

    glm::vec3 a = pts[m_railSeg];
    glm::vec3 b = pts[m_railSeg + 1];
    float segLen = std::max(glm::length(b - a), 0.01f);
    glm::vec3 segDir = (b - a) / segLen;
    glm::vec3 travelDir = segDir * m_railDir;

    // Downhill rails accelerate!
    m_grindSpeed += (-travelDir.y * kGravity * 0.85f) * dt;
    m_grindSpeed = clampf(m_grindSpeed, 6.5f, 30.0f);

    // Exact distance-based traversal across kinked rail segments (no speed jumps!)
    float remainingDist = m_grindSpeed * dt;
    m_currentGrindDist += remainingDist;

    int safetyIter = 0;
    while (remainingDist > 0.0f && safetyIter++ < 8) {
        a = pts[m_railSeg];
        b = pts[m_railSeg + 1];
        segLen = std::max(glm::length(b - a), 0.01f);
        if (m_railDir > 0.0f) {
            float distToEnd = (1.0f - m_railT) * segLen;
            if (remainingDist <= distToEnd) {
                m_railT += remainingDist / segLen;
                remainingDist = 0.0f;
            } else {
                remainingDist -= distToEnd;
                if (m_railSeg + 1 < numSegs) {
                    m_railSeg++;
                    m_railT = 0.0f;
                } else if (isClosedLoop) {
                    m_railSeg = 0;
                    m_railT = 0.0f;
                } else {
                    m_state = SkaterState::Airborne;
                    m_railCooldown = 0.25f;
                    m_velocity = safeNormalize((b - a) * m_railDir) * m_grindSpeed + glm::vec3(0, 3.2f, 0);
                    m_boardSpinEuler = glm::vec3(0.0f);
                    return;
                }
            }
        } else {
            float distToStart = m_railT * segLen;
            if (remainingDist <= distToStart) {
                m_railT -= remainingDist / segLen;
                remainingDist = 0.0f;
            } else {
                remainingDist -= distToStart;
                if (m_railSeg > 0) {
                    m_railSeg--;
                    m_railT = 1.0f;
                } else if (isClosedLoop) {
                    m_railSeg = numSegs - 1;
                    m_railT = 1.0f;
                } else {
                    m_state = SkaterState::Airborne;
                    m_railCooldown = 0.25f;
                    m_velocity = safeNormalize((b - a) * m_railDir) * m_grindSpeed + glm::vec3(0, 3.2f, 0);
                    m_boardSpinEuler = glm::vec3(0.0f);
                    return;
                }
            }
        }
    }

    a = pts[m_railSeg];
    b = pts[m_railSeg + 1];
    glm::vec3 railPt = glm::mix(a, b, clampf(m_railT, 0.0f, 1.0f));
    m_position = railPt + glm::vec3(0.0f, kBoardHeightOffset, 0.0f);
    m_forward = safeNormalize((b - a) * m_railDir);
    m_up = glm::vec3(0, 1, 0);
    m_velocity = m_forward * m_grindSpeed;
    m_leanAngle = m_balance * 0.55f;

    tricks.addContinuousPoints(420.0f, dt);
    ev.emitSparks = rails[m_railIdx].isMetal;
    ev.sparkPosition = railPt;
}

void SkatePhysics::stepManual(float dt, const SkateInput& in, const SpatialBVH& bvh, TrickSystem& tricks, PhysicsEvents& ev) {
    // Allow pressing M again to cleanly drop out of manual and bank combo!
    if (in.manualPressed) {
        m_state = SkaterState::Grounded;
        m_balance = 0.0f;
        m_revertWindow = 0.0f;
        tricks.bankCombo(true);
        return;
    }

    if (in.ollieHeld) {
        m_ollieCharge = clampf(m_ollieCharge + dt * 2.0f, 0.0f, 1.0f);
    }
    if (in.ollieReleased) {
        float pop = 0.90f + 0.25f * m_ollieCharge;
        triggerOllie(pop, tricks, ev);
        return;
    }

    // Balance physics controlled by forward/back throttle
    float wobble = m_balance * 1.9f;
    m_balanceVel += (wobble + in.throttle * 4.0f) * dt;
    m_balanceVel *= std::max(0.0f, 1.0f - 2.0f * dt);
    m_balance += m_balanceVel * dt;

    if (std::abs(m_balance) >= 1.0f) {
        m_state = SkaterState::Bailed;
        m_bailTimer = 1.3f;
        tricks.bailCombo();
        ev.didBail = true;
        return;
    }

    // Gentle steering during manual
    float yawDelta = -in.steer * 1.8f * dt;
    m_forward = safeNormalize(projectOntoPlane(glm::angleAxis(yawDelta, m_up) * m_forward, m_up), m_forward);
    float spd = std::max(0.0f, speed() - 1.15f * dt);
    m_velocity = m_forward * spd;
    glm::vec3 nextPos = m_position + m_velocity * dt;

    // Resolve walls during manual so skater cannot clip through boxes/walls
    resolveWalls(nextPos, m_velocity, 0.55f, 0.38f, bvh);

    if (speed() < 1.2f) {
        m_position = nextPos;
        m_state = SkaterState::Grounded;
        m_balance = 0.0f;
        tricks.bankCombo(true);
        return;
    }

    RayHit hit = bvh.raycast(nextPos + m_up * 0.6f, -m_up, 1.4f);
    if (!hit.hit) {
        hit = bvh.raycast(nextPos + glm::vec3(0, 0.6f, 0), glm::vec3(0, -1, 0), 1.4f);
    }
    if (hit.hit && hit.normal.y > 0.2f) {
        m_position = hit.point + hit.normal * kBoardHeightOffset;
        m_up = safeNormalize(glm::mix(m_up, hit.normal, clampf(14.0f * dt, 0.0f, 1.0f)));
        m_forward = safeNormalize(projectOntoPlane(m_forward, m_up), m_forward);
        m_surfaceType = hit.surfaceType;
    } else {
        m_position = nextPos;
        m_state = SkaterState::Airborne;
        m_airTime = 0.0f;
        m_launchY = m_position.y;
        m_peakAirHeight = 0.0f;
        m_airSpinAccumDeg = 0.0f;
        return;
    }

    tricks.addContinuousPoints(280.0f, dt);
}

void SkatePhysics::stepBailed(float dt, const SpatialBVH& bvh) {
    m_bailTimer -= dt;
    m_velocity.y -= kGravity * dt;
    m_velocity.x *= std::max(0.0f, 1.0f - 2.5f * dt);
    m_velocity.z *= std::max(0.0f, 1.0f - 2.5f * dt);
    m_position += m_velocity * dt;

    resolveWalls(m_position, m_velocity, 0.45f, 0.38f, bvh);

    RayHit hit = bvh.raycast(m_position + glm::vec3(0, 0.6f, 0), glm::vec3(0, -1, 0), 1.1f);
    if (hit.hit) {
        m_position = hit.point + hit.normal * kBoardHeightOffset;
        m_velocity.y = 0.0f;
        m_up = hit.normal;
    }

    if (m_bailTimer <= 0.0f) {
        m_state = SkaterState::Grounded;
        m_velocity = glm::vec3(0.0f);
        m_up = glm::vec3(0, 1, 0);
        m_balance = 0.0f;
    }
}

void SkatePhysics::checkGapsAndPads(const std::vector<GapTrigger>& gaps, const std::vector<SpeedPad>& speedPads,
                                    TrickSystem& tricks, PhysicsEvents& ev) {
    // Speed boost pads
    for (const auto& pad : speedPads) {
        if (glm::distance(m_position, pad.position) < pad.radius) {
            glm::vec3 d = safeNormalize(pad.direction);
            if (glm::length(m_velocity) < pad.boostSpeed) {
                m_velocity = d * pad.boostSpeed;
                m_forward = safeNormalize(glm::vec3(d.x, 0.0f, d.z), m_forward);
                if (m_speedPadCooldown <= 0.0f) {
                    ev.didSpeedBoost = true;
                    m_speedPadCooldown = 0.6f;
                }
            }
        }
    }

    // Bidirectional Gap start / end detection
    for (size_t i = 0; i < gaps.size(); ++i) {
        const auto& g = gaps[i];
        if (m_activeGapStartIdx < 0) {
            if (m_state == SkaterState::Airborne) {
                if (glm::distance(m_position, g.startCenter) < g.radius) {
                    m_activeGapStartIdx = static_cast<int>(i);
                    m_activeGapReverse = false;
                    m_activeGapTimer = 4.5f;
                } else if (glm::distance(m_position, g.endCenter) < g.radius) {
                    m_activeGapStartIdx = static_cast<int>(i);
                    m_activeGapReverse = true;
                    m_activeGapTimer = 4.5f;
                }
            }
        } else if (m_activeGapStartIdx == static_cast<int>(i)) {
            const glm::vec3& targetEnd = m_activeGapReverse ? g.startCenter : g.endCenter;
            if (glm::distance(m_position, targetEnd) < g.radius) {
                tricks.triggerGap(g.name, g.bonusPoints);
                ev.didTriggerGap = true;
                ev.triggeredGapName = g.name;
                m_activeGapStartIdx = -1;
                m_activeGapTimer = 0.0f;
            }
        }
    }
}

} // namespace apex
