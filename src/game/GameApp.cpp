#include "game/GameApp.hpp"
#include "render/GLApi.hpp"
#include "core/MathUtils.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <cmath>

namespace apex {

static void glfwErrorCallback(int error, const char* desc) {
    std::cerr << "[GLFW Error " << error << "] " << desc << "\n";
}

bool GameApp::init(int width, int height, bool headlessAudio) {
    m_width = width;
    m_height = height;

    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "[GameApp] Failed to initialize GLFW.\n";
        return false;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_SAMPLES, 4);

    m_window = glfwCreateWindow(m_width, m_height, "APEX SKATE 3D — Sunset Bay Metropolis", nullptr, nullptr);
    if (!m_window) {
        std::cerr << "[GameApp] Failed to create OpenGL 4.1 window.\n";
        glfwTerminate();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSwapInterval(1); // VSync

    if (!gl::loadFunctions()) {
        std::cerr << "[GameApp] Failed to load OpenGL 4.1 core functions.\n";
        return false;
    }

    m_profile.loadFromFile("apex_profile.json");

    if (!m_renderer.init(m_width, m_height)) {
        std::cerr << "[GameApp] Failed to initialize PBRRenderer.\n";
        return false;
    }
    if (!m_particles.init(4096)) {
        std::cerr << "[GameApp] Failed to initialize ParticleSystem.\n";
        return false;
    }

    // Generate the colossal 6-district open-world Sunset Bay Metropolis
    m_world = WorldGenerator::generateSunsetBayMetropolis();
    m_worldMeshHandles.clear();
    for (const auto& batch : m_world.batches) {
        int handle = m_renderer.uploadMesh(batch.mesh, batch.material, batch.tint);
        m_worldMeshHandles.push_back(handle);
    }

    // Point lights from world streetlamps & stadium towers
    std::vector<PointLight> lights;
    lights.reserve(m_world.lights.size());
    for (const auto& wl : m_world.lights) {
        lights.push_back({wl.position, wl.color, wl.intensity, wl.radius});
    }
    m_renderer.setPointLights(lights);

    // Collectible floating faceted diamond crystal mesh
    m_collectibleBoxMesh = m_renderer.uploadMesh(MeshBuilder::createDiamond(0.45f, 0.85f), MaterialId::NeonEmissive);

    // Skater & board meshes
    m_skaterModel.initMeshes(m_renderer);

    // Challenges, audio & ImGui HUD
    m_challenges.init(m_profile);
    m_audio.init(headlessAudio);
    m_hud.init(m_window);

    teleportToDistrict(0);
    return true;
}

void GameApp::teleportToDistrict(int index) {
    if (index < 0 || index >= static_cast<int>(m_world.districts.size())) return;
    m_currentDistrict = index;
    const auto& d = m_world.districts[index];
    m_physics.reset(d.spawnPos, d.spawnYaw);
    m_camera.reset(m_physics.position(), m_physics.forward());
}

void GameApp::pollInput(float /*dt*/) {
    auto keyDown = [&](int k) { return glfwGetKey(m_window, k) == GLFW_PRESS; };

    bool esc = keyDown(GLFW_KEY_ESCAPE);
    if (esc && !m_prevEsc) {
        m_paused = !m_paused;
    }
    m_prevEsc = esc;

    bool rKey = keyDown(GLFW_KEY_R);
    if (rKey && !m_prevR && !m_paused) {
        if (m_replay.isReplaying()) m_replay.exitReplay();
        else m_replay.enterReplay();
    }
    m_prevR = rKey;

    bool cKey = keyDown(GLFW_KEY_C);
    if (cKey && !m_prevC && !m_paused) {
        m_camera.cycleMode();
    }
    m_prevC = cKey;

    bool hKey = keyDown(GLFW_KEY_H);
    if (hKey && !m_prevH && !m_paused) {
        m_hud.toggleControls();
    }
    m_prevH = hKey;

    bool tabKey = keyDown(GLFW_KEY_TAB);
    if (tabKey && !m_prevTab && !m_paused && !m_replay.isReplaying()) {
        m_physics.toggleStance();
    }
    m_prevTab = tabKey;

    // Quick number keys 1-6 (edge-triggered) to fast-travel across the 6 districts!
    for (int i = 0; i < 6; ++i) {
        bool down = keyDown(GLFW_KEY_1 + i);
        if (down && !m_prevDigit[i] && !m_paused && !m_replay.isReplaying()) {
            teleportToDistrict(i);
        }
        m_prevDigit[i] = down;
    }

    // Mouse look for Orbit / Free Drone cameras (ignore when hovering ImGui menus)
    double mx = 0.0, my = 0.0;
    glfwGetCursorPos(m_window, &mx, &my);
    if (m_firstMouse) {
        m_lastMouseX = mx;
        m_lastMouseY = my;
        m_firstMouse = false;
    }
    if (!m_hud.wantsMouseCapture() && glfwGetMouseButton(m_window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) {
        m_mouseDeltaX = static_cast<float>(mx - m_lastMouseX);
        m_mouseDeltaY = static_cast<float>(my - m_lastMouseY);
    } else {
        m_mouseDeltaX = 0.0f;
        m_mouseDeltaY = 0.0f;
    }
    m_lastMouseX = mx;
    m_lastMouseY = my;

    // Build skate input (suppressed while paused, replaying, or flying FreeDrone camera)
    m_input = {};
    if (!m_paused && !m_replay.isReplaying() && m_camera.mode() != CameraMode::FreeDrone) {
        if (keyDown(GLFW_KEY_W) || keyDown(GLFW_KEY_UP))    m_input.throttle += 1.0f;
        if (keyDown(GLFW_KEY_S) || keyDown(GLFW_KEY_DOWN))  m_input.throttle -= 1.0f;
        if (keyDown(GLFW_KEY_A) || keyDown(GLFW_KEY_LEFT))  m_input.steer -= 1.0f;
        if (keyDown(GLFW_KEY_D) || keyDown(GLFW_KEY_RIGHT)) m_input.steer += 1.0f;

        bool space = keyDown(GLFW_KEY_SPACE);
        m_input.ollieHeld = space;
        m_input.ollieReleased = (!space && m_prevSpace);
        m_prevSpace = space;

        bool j = keyDown(GLFW_KEY_J);
        m_input.flipPressed = (j && !m_prevJ);
        m_prevJ = j;

        m_input.grabHeld = keyDown(GLFW_KEY_K);

        bool l = keyDown(GLFW_KEY_L);
        m_input.grindPressed = l; // Allow holding/tapping L to lock onto rails
        m_prevL = l;

        bool m = keyDown(GLFW_KEY_M);
        m_input.manualPressed = (m && !m_prevM);
        m_prevM = m;

        bool f = keyDown(GLFW_KEY_F);
        m_input.revertPressed = (f && !m_prevF);
        m_prevF = f;

        m_input.powerslideHeld = keyDown(GLFW_KEY_LEFT_SHIFT) || keyDown(GLFW_KEY_RIGHT_SHIFT);
        m_input.spinLeft = keyDown(GLFW_KEY_Q);
        m_input.spinRight = keyDown(GLFW_KEY_E);
    }
}

void GameApp::updateSimulation(float dt) {
    if (m_profile.graphics.autoCycleTime) {
        m_profile.graphics.timeOfDay = std::fmod(m_profile.graphics.timeOfDay + dt * m_profile.graphics.timeCycleSpeed, 24.0f);
    }

    if (m_paused) return;

    if (m_replay.isReplaying()) {
        m_replay.updatePlayback(dt);
        ReplayFrame rf = m_replay.interpolatedFrame();
        float df = (glfwGetKey(m_window, GLFW_KEY_W) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_S) == GLFW_PRESS ? 1.0f : 0.0f);
        float dr = (glfwGetKey(m_window, GLFW_KEY_D) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_A) == GLFW_PRESS ? 1.0f : 0.0f);
        float du = (glfwGetKey(m_window, GLFW_KEY_E) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_Q) == GLFW_PRESS ? 1.0f : 0.0f);
        m_camera.update(dt, rf.pose.position, rf.pose.forward, rf.pose.forward * (rf.speedKmh / 3.6f),
                        rf.pose.state, m_profile.graphics.fovDegrees, m_mouseDeltaX, m_mouseDeltaY, df, dr, du,
                        &m_world.bvh);
        m_particles.update(dt * m_replay.playbackSpeed());
        return;
    }

    // Sub-stepped physics at 120Hz for razor-sharp rail & vert transition stability
    int subSteps = 2;
    float subDt = dt / static_cast<float>(subSteps);
    for (int s = 0; s < subSteps; ++s) {
        SkateInput subIn = m_input;
        if (s > 0) {
            subIn.ollieReleased = false;
            subIn.flipPressed = false;
            subIn.manualPressed = false;
            subIn.revertPressed = false;
        }
        PhysicsEvents ev = m_physics.step(subDt, subIn, m_world.bvh, m_world.rails, m_world.gaps, m_world.speedPads, m_tricks);
        m_profile.totalDistanceMeters += ev.stepDistance;

        if (ev.didOllie) m_audio.playOlliePop();
        if (ev.didFlip) {
            m_audio.playTrickChime(m_tricks.isApexReady());
            if (m_tricks.isApexReady()) {
                m_particles.emitTrickBurst(m_physics.position(), {3.5f, 1.8f, 0.35f}, 24);
            }
        }
        if (ev.didLand) {
            m_audio.playLandingThud(ev.landingImpactSpeed);
            m_particles.emitLandingDust(m_physics.position(), ev.landingImpactSpeed, 14);
            if (m_profile.graphics.enableCameraShake && ev.landingImpactSpeed > 5.0f) {
                m_camera.addShake(clampf((ev.landingImpactSpeed - 5.0f) / 14.0f, 0.0f, 0.45f));
            }
        }
        if (ev.didBail) {
            m_audio.playBailCrash();
            m_particles.emitLandingDust(m_physics.position(), 12.0f, 22);
            if (m_profile.graphics.enableCameraShake) {
                m_camera.addShake(0.85f);
            }
        }
        if (ev.didStartGrind) {
            m_audio.playRailClank();
            m_audio.playTrickChime(false);
            m_particles.emitGrindSparks(m_physics.position(), m_physics.velocity(), 10);
        }
        if (ev.didSwitchGrind) {
            m_audio.playRailClank();
            m_audio.playTrickChime(m_tricks.isApexReady());
            m_particles.emitGrindSparks(m_physics.position(), m_physics.velocity(), 8);
        }
        if (ev.didStartWallride) {
            m_audio.playTrickChime(false);
            m_particles.emitLandingDust(m_physics.position(), 6.0f, 8);
        }
        if (ev.didSpeedBoost) {
            m_audio.playSpeedBoost();
            m_particles.emitTrickBurst(m_physics.position(), {0.25f, 2.2f, 4.0f}, 20);
            if (m_profile.graphics.enableCameraShake) {
                m_camera.addShake(0.28f);
            }
        }
        if (ev.didTriggerGap) {
            m_profile.discoveredGaps.insert(ev.triggeredGapName);
            m_audio.playComboBank(true);
            m_particles.emitTrickBurst(m_physics.position(), {0.4f, 2.8f, 4.0f}, 36);
        }
        if (ev.emitSparks) {
            m_particles.emitGrindSparks(ev.sparkPosition, m_physics.velocity(), 4);
        }
        if (ev.emitPowerslide) {
            m_particles.emitPowerslideSmoke(m_physics.position(), m_physics.velocity(), 2);
        }
    }

    m_tricks.update(dt);
    int64_t bankedScore = 0;
    int bankedTricks = 0;
    if (m_tricks.consumeRecentBank(bankedScore, bankedTricks)) {
        m_profile.totalCareerScore += bankedScore;
        m_profile.totalTricksLanded += bankedTricks;
        m_audio.playComboBank(bankedScore >= 8000);
        if (bankedScore >= 5000) {
            m_particles.emitTrickBurst(m_physics.position(), {3.2f, 2.2f, 0.35f}, 28);
        }
    }

    bool pickedUp = m_challenges.update(dt, m_physics.position(), m_physics.peakAirHeight(), m_physics.currentGrindDist(),
                                        m_tricks, m_world, m_profile);
    if (pickedUp) {
        m_audio.playCollectiblePickup();
        m_particles.emitTrickBurst(m_physics.position() + glm::vec3(0.0f, 0.8f, 0.0f), {3.5f, 2.6f, 0.4f}, 32);
    }

    // Ambient floating sunlit dust motes (framerate-independent accumulator)
    m_moteAccum += dt;
    while (m_moteAccum >= 0.10f) {
        m_moteAccum -= 0.10f;
        m_particles.emitAmbientMotes(m_physics.position(), 22.0f, 1);
    }
    m_particles.update(dt);

    // Record frame into 30s ring buffer for instant highlight replay!
    ReplayFrame rf;
    rf.pose = SkaterModel::captureFromPhysics(m_physics, m_tricks.isApexReady());
    rf.speedKmh = m_physics.speedKmh();
    rf.activeTrickText = m_tricks.buildComboString();
    m_replay.recordFrame(rf);

    // Update camera (supports FreeDrone WASD/QE flight even outside replay!)
    float df = 0.0f, dr = 0.0f, du = 0.0f;
    if (m_camera.mode() == CameraMode::FreeDrone) {
        df = (glfwGetKey(m_window, GLFW_KEY_W) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_S) == GLFW_PRESS ? 1.0f : 0.0f);
        dr = (glfwGetKey(m_window, GLFW_KEY_D) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_A) == GLFW_PRESS ? 1.0f : 0.0f);
        du = (glfwGetKey(m_window, GLFW_KEY_E) == GLFW_PRESS ? 1.0f : 0.0f) - (glfwGetKey(m_window, GLFW_KEY_Q) == GLFW_PRESS ? 1.0f : 0.0f);
    }
    m_camera.update(dt, m_physics.position(), m_physics.forward(), m_physics.velocity(),
                    m_physics.state(), m_profile.graphics.fovDegrees, m_mouseDeltaX, m_mouseDeltaY, df, dr, du,
                    &m_world.bvh);

    // Update procedural audio telemetry
    AudioTelemetry tel;
    tel.speed = m_physics.speed();
    tel.grounded = (m_physics.state() == SkaterState::Grounded || m_physics.state() == SkaterState::Manual);
    tel.grinding = (m_physics.state() == SkaterState::Grinding);
    tel.powersliding = m_physics.isPowersliding();
    tel.airborne = (m_physics.state() == SkaterState::Airborne || m_physics.state() == SkaterState::Wallride);
    tel.surfaceType = m_physics.groundSurfaceType();
    tel.masterVolume = m_profile.graphics.masterVolume;
    tel.enableMusic = m_profile.graphics.enableMusic;
    m_audio.updateTelemetry(tel);
}

void GameApp::renderFrame() {
    glfwGetFramebufferSize(m_window, &m_width, &m_height);
    if (m_width <= 0 || m_height <= 0) return;
    m_renderer.resize(m_width, m_height);

    float aspect = static_cast<float>(m_width) / static_cast<float>(m_height);
    float speedFactor = clampf((m_physics.speed() - 12.0f) / 24.0f, 0.0f, 1.0f);

    m_renderer.beginFrame(m_camera.viewMatrix(), m_camera.projMatrix(aspect),
                          m_camera.position(), m_profile.graphics, m_elapsedTime, speedFactor);

    // 1. Submit all world architectural batches
    for (size_t i = 0; i < m_world.batches.size(); ++i) {
        DrawCommand cmd;
        cmd.meshHandle = m_worldMeshHandles[i];
        cmd.model = glm::mat4(1.0f);
        cmd.tint = m_world.batches[i].tint;
        cmd.emissiveColor = m_world.batches[i].emissiveColor;
        cmd.emissiveStrength = m_world.batches[i].emissiveStrength;
        cmd.castShadow = (m_world.batches[i].material != MaterialId::AsphaltRoad);
        m_renderer.submit(cmd);
    }

    // 2. Submit floating glowing S-K-A-T-E letters & Golden Tapes
    for (const auto& c : m_world.collectibles) {
        if (c.collected) continue;
        float bob = std::sin(m_elapsedTime * 3.2f + c.position.x) * 0.25f;
        glm::mat4 xf = glm::translate(glm::mat4(1.0f), c.position + glm::vec3(0, bob, 0)) *
                       glm::rotate(glm::mat4(1.0f), m_elapsedTime * 2.2f, glm::vec3(0, 1, 0)) *
                       glm::rotate(glm::mat4(1.0f), 0.65f, glm::vec3(1, 0, 1));
        DrawCommand cmd;
        cmd.meshHandle = m_collectibleBoxMesh;
        cmd.model = xf;
        cmd.emissiveColor = (c.type == CollectibleType::GoldenTape) ? glm::vec3(1.0f, 0.82f, 0.15f)
                                                                    : glm::vec3(0.15f, 0.92f, 1.0f);
        cmd.emissiveStrength = 3.2f;
        cmd.castShadow = false;
        m_renderer.submit(cmd);
    }

    // 3. Submit animated Skater & Skateboard (either live or interpolated Replay frame!)
    SkaterPoseSnapshot pose = m_replay.isReplaying()
                              ? m_replay.interpolatedFrame().pose
                              : SkaterModel::captureFromPhysics(m_physics, m_tricks.isApexReady());
    m_skaterModel.submitDrawCalls(m_renderer, pose, m_profile.customization, m_elapsedTime);

    // 4. Execute full HDR PBR + CSM + Sky + Particles + SSAO + Bloom + ACES Post-Processing
    m_renderer.endFrame(&m_particles);

    // 5. Render ImGui HUD & Menus
    HudActions act = m_hud.render(m_physics, m_tricks, m_challenges, m_replay, m_camera,
                                  m_world, m_profile, m_paused, m_fps);

    if (act.teleportDistrictIndex >= 0) {
        teleportToDistrict(act.teleportDistrictIndex);
        m_paused = false;
    }
    if (act.restartRun) {
        teleportToDistrict(m_currentDistrict);
        m_tricks.resetSession();
        m_paused = false;
    }
    if (act.startFreeSkate) {
        m_challenges.startMode(GameMode::FreeSkate);
        m_tricks.resetSession();
        m_paused = false;
    }
    if (act.startTwoMinuteMode) {
        m_challenges.startMode(GameMode::TwoMinuteAttack);
        m_tricks.resetSession();
        teleportToDistrict(m_currentDistrict);
        m_paused = false;
    }
    if (act.startSkateHunt) {
        for (auto& c : m_world.collectibles) c.collected = false;
        m_challenges.startMode(GameMode::SkateHunt);
        m_tricks.resetSession();
        teleportToDistrict(0);
        m_paused = false;
    }
    if (act.toggleReplay) {
        if (m_replay.isReplaying()) m_replay.exitReplay();
        else m_replay.enterReplay();
        m_paused = false;
    }
    if (act.togglePause) m_paused = !m_paused;
    if (act.saveProfile) m_profile.saveToFile("apex_profile.json");
    if (act.quitGame) glfwSetWindowShouldClose(m_window, GLFW_TRUE);

    glfwSwapBuffers(m_window);
}

void GameApp::run(int maxFrames) {
    double lastTime = glfwGetTime();
    int frames = 0;
    while (!glfwWindowShouldClose(m_window)) {
        if (maxFrames > 0 && frames >= maxFrames) break;
        double now = glfwGetTime();
        float dt = clampf(static_cast<float>(now - lastTime), 0.001f, 0.05f);
        lastTime = now;
        m_elapsedTime += dt;
        m_fps = lerpf(m_fps, 1.0f / std::max(dt, 0.0001f), 0.08f);

        glfwPollEvents();
        pollInput(dt);
        updateSimulation(dt);
        renderFrame();
        ++frames;
    }
    if (maxFrames <= 0) {
        m_profile.saveToFile("apex_profile.json");
    }
}

void GameApp::shutdown() {
    m_audio.shutdown();
    m_hud.shutdown();
    m_particles.destroy();
    m_renderer.destroy();
    if (m_window) {
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
    glfwTerminate();
}

} // namespace apex
