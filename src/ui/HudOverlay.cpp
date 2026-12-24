#include "ui/HudOverlay.hpp"
#include "core/MathUtils.hpp"
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <cstdio>
#include <cmath>

namespace apex {

bool HudOverlay::init(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.IniFilename = nullptr; // Don't clutter workspace with imgui.ini

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 10.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.WindowBorderSize = 1.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.08f, 0.12f, 0.86f);
    style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.88f, 0.28f, 0.18f, 0.92f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.16f, 0.22f, 0.32f, 0.90f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.95f, 0.38f, 0.18f, 0.95f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(1.0f, 0.48f, 0.22f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.0f, 0.45f, 0.18f, 1.0f);
    style.Colors[ImGuiCol_PlotHistogram] = ImVec4(1.0f, 0.55f, 0.12f, 1.0f);

    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) return false;
    if (!ImGui_ImplOpenGL3_Init("#version 410 core")) return false;
    m_initialized = true;
    return true;
}

void HudOverlay::shutdown() {
    if (m_initialized) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        m_initialized = false;
    }
}

HudActions HudOverlay::render(const SkatePhysics& physics,
                              const TrickSystem& tricks,
                              const ChallengeSystem& challenges,
                              ReplaySystem& replay,
                              CameraController& camera,
                              const WorldData& world,
                              PlayerProfile& profile,
                              bool isPaused,
                              float fps) {
    HudActions actions;
    if (!m_initialized) return actions;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    if (replay.isReplaying()) {
        drawReplayBar(replay, camera, actions);
    } else {
        drawGameplayHud(physics, tricks, challenges, camera, world, fps);
    }

    if (isPaused) {
        drawPauseMenu(world, challenges, profile, actions);
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return actions;
}

void HudOverlay::drawGameplayHud(const SkatePhysics& physics,
                                 const TrickSystem& tricks,
                                 const ChallengeSystem& challenges,
                                 const CameraController& camera,
                                 const WorldData& world,
                                 float fps) {
    ImGuiIO& io = ImGui::GetIO();
    float W = io.DisplaySize.x;
    float H = io.DisplaySize.y;
    ImGuiWindowFlags hudFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

    // ------------------------------------------------------------------------
    // Top-Left: Score, Apex Flow Meter, District & S-K-A-T-E Status
    // ------------------------------------------------------------------------
    ImGui::SetNextWindowPos(ImVec2(18, 18), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.72f);
    if (ImGui::Begin("##ScoreHud", nullptr, hudFlags)) {
        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.18f, 1.0f), "APEX SKATE 3D");
        ImGui::SameLine();
        ImGui::TextDisabled("| %.0f FPS", fps);

        ImGui::Separator();
        ImGui::SetWindowFontScale(1.45f);
        ImGui::Text("SCORE: %lld", static_cast<long long>(tricks.totalScore()));
        ImGui::SetWindowFontScale(1.0f);

        if (challenges.mode() == GameMode::TwoMinuteAttack) {
            int secs = static_cast<int>(std::ceil(challenges.timeRemaining()));
            ImGui::TextColored(secs <= 15 ? ImVec4(1, 0.25f, 0.25f, 1) : ImVec4(0.3f, 0.95f, 1.0f, 1),
                               "2-MIN ATTACK: %02d:%02d", secs / 60, secs % 60);
        }

        // Apex Flow special meter
        float flowFrac = tricks.apexFlow() / 100.0f;
        const char* flowLabel = tricks.isApexReady() ? "APEX FLOW MAX! (SPECIAL READY)" : "APEX FLOW";
        ImGui::ProgressBar(flowFrac, ImVec2(240, 16), flowLabel);

        // District & Collectibles
        std::string district = world.findNearestDistrictName(physics.position());
        ImGui::TextColored(ImVec4(0.75f, 0.88f, 1.0f, 1.0f), "District: %s", district.c_str());

        const char* letters[5] = {"S", "K", "A", "T", "E"};
        ImGui::Text("S-K-A-T-E: ");
        for (int i = 0; i < 5; ++i) {
            ImGui::SameLine(0, 6);
            bool got = (i < static_cast<int>(world.collectibles.size()) && world.collectibles[i].collected);
            ImGui::TextColored(got ? ImVec4(1.0f, 0.85f, 0.15f, 1.0f) : ImVec4(0.4f, 0.42f, 0.46f, 1.0f), "%s", letters[i]);
        }
    }
    ImGui::End();

    // ------------------------------------------------------------------------
    // Top-Right: Speedometer, Stance, Camera Mode & Quick Keys
    // ------------------------------------------------------------------------
    ImGui::SetNextWindowPos(ImVec2(W - 18, 18), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
    ImGui::SetNextWindowBgAlpha(0.70f);
    if (ImGui::Begin("##TelemetryHud", nullptr, hudFlags)) {
        ImGui::SetWindowFontScale(1.35f);
        ImGui::Text("%.1f KM/H", physics.speedKmh());
        ImGui::SetWindowFontScale(1.0f);
        ImGui::Text("Stance: %s", physics.isSwitchStance() ? "SWITCH" : "REGULAR");
        ImGui::Text("Camera [C]: %s", camera.modeName());
        if (m_showControls) {
            ImGui::Separator();
            ImGui::TextDisabled("W/S: Push/Brake | A/D: Carve/Spin");
            ImGui::TextDisabled("Space: Hold+Release Ollie");
            ImGui::TextDisabled("J: Flip | K: Grab | L: Grind");
            ImGui::TextDisabled("M: Manual | Shift: Powerslide");
            ImGui::TextDisabled("Q/E: Spin | R: Replay | Esc: Menu");
        }
    }
    ImGui::End();

    // ------------------------------------------------------------------------
    // Bottom-Center: Live Active Combo Chain Ticker
    // ------------------------------------------------------------------------
    if (tricks.hasActiveCombo()) {
        ImGui::SetNextWindowPos(ImVec2(W * 0.5f, H - 56), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
        ImGui::SetNextWindowBgAlpha(0.78f);
        if (ImGui::Begin("##ComboHud", nullptr, hudFlags)) {
            ImVec4 col = tricks.isApexReady() ? ImVec4(1.0f, 0.85f, 0.2f, 1.0f) : ImVec4(0.25f, 0.95f, 1.0f, 1.0f);
            ImGui::SetWindowFontScale(1.55f);
            ImGui::TextColored(col, "%lld x %d = %lld",
                               static_cast<long long>(tricks.currentComboBase()),
                               tricks.currentMultiplier(),
                               static_cast<long long>(tricks.currentComboTotal()));
            ImGui::SetWindowFontScale(1.08f);
            ImGui::Text("%s", tricks.buildComboString().c_str());
            ImGui::SetWindowFontScale(1.0f);
        }
        ImGui::End();
    }

    // ------------------------------------------------------------------------
    // Center-Top Floating Banners (Gaps, Special Tricks, Big Combos, Bails)
    // ------------------------------------------------------------------------
    float bannerY = 85.0f;
    for (const auto& b : tricks.banners()) {
        ImGui::SetNextWindowPos(ImVec2(W * 0.5f, bannerY), ImGuiCond_Always, ImVec2(0.5f, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.75f);
        std::string wid = "##Banner" + b.text + std::to_string(b.points);
        if (ImGui::Begin(wid.c_str(), nullptr, hudFlags)) {
            ImVec4 col(0.35f, 1.0f, 0.55f, 1.0f);
            if (b.isBail) col = ImVec4(1.0f, 0.25f, 0.22f, 1.0f);
            else if (b.isGap) col = ImVec4(0.25f, 0.85f, 1.0f, 1.0f);
            else if (b.isSpecial) col = ImVec4(1.0f, 0.82f, 0.15f, 1.0f);

            ImGui::SetWindowFontScale(1.35f);
            if (b.isBail) {
                ImGui::TextColored(col, "%s (%lld LOST)", b.text.c_str(), static_cast<long long>(b.points));
            } else {
                ImGui::TextColored(col, "%s +%lld", b.text.c_str(), static_cast<long long>(b.points));
            }
            ImGui::SetWindowFontScale(1.0f);
        }
        ImGui::End();
        bannerY += 48.0f;
    }

    // ------------------------------------------------------------------------
    // Balance Arc Meter (Grinding = horizontal, Manual = vertical)
    // ------------------------------------------------------------------------
    if (physics.state() == SkaterState::Grinding) {
        drawBalanceMeter(physics.balanceValue(), false);
    } else if (physics.state() == SkaterState::Manual) {
        drawBalanceMeter(physics.balanceValue(), true);
    }

    // 2-Minute Attack Finish Overlay
    if (challenges.isRunFinished()) {
        ImGui::SetNextWindowPos(ImVec2(W * 0.5f, H * 0.4f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
        if (ImGui::Begin("##RunFinish", nullptr, hudFlags)) {
            ImGui::SetWindowFontScale(1.8f);
            ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "RUN COMPLETE!");
            ImGui::Text("FINAL SCORE: %lld", static_cast<long long>(tricks.totalScore()));
            ImGui::Text("RANK: %s", challenges.medalForScore(tricks.totalScore()));
            ImGui::SetWindowFontScale(1.0f);
            ImGui::Text("Press ESC to start a new run or free skate.");
        }
        ImGui::End();
    }
}

void HudOverlay::drawBalanceMeter(float balance, bool vertical) {
    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float cx = io.DisplaySize.x * 0.5f;
    float cy = io.DisplaySize.y * 0.68f;
    float b = clampf(balance, -1.0f, 1.0f);

    if (!vertical) {
        float halfW = 90.0f;
        dl->AddRectFilled({cx - halfW, cy - 8}, {cx + halfW, cy + 8}, IM_COL32(15, 20, 30, 210), 6.0f);
        dl->AddLine({cx, cy - 12}, {cx, cy + 12}, IM_COL32(100, 255, 160, 220), 2.0f);
        float px = cx + b * (halfW - 6.0f);
        ImU32 col = (std::abs(b) > 0.72f) ? IM_COL32(255, 70, 60, 255) : IM_COL32(255, 205, 50, 255);
        dl->AddCircleFilled({px, cy}, 9.0f, col);
    } else {
        float halfH = 75.0f;
        float vx = cx + 115.0f;
        dl->AddRectFilled({vx - 8, cy - halfH}, {vx + 8, cy + halfH}, IM_COL32(15, 20, 30, 210), 6.0f);
        dl->AddLine({vx - 12, cy}, {vx + 12, cy}, IM_COL32(100, 255, 160, 220), 2.0f);
        float py = cy - b * (halfH - 6.0f);
        ImU32 col = (std::abs(b) > 0.72f) ? IM_COL32(255, 70, 60, 255) : IM_COL32(80, 220, 255, 255);
        dl->AddCircleFilled({vx, py}, 9.0f, col);
    }
}

void HudOverlay::drawReplayBar(ReplaySystem& replay, CameraController& camera, HudActions& actions) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y - 24), ImGuiCond_Always, ImVec2(0.5f, 1.0f));
    ImGui::SetNextWindowSize(ImVec2(660, 118), ImGuiCond_Always);
    if (ImGui::Begin("CINEMATIC REPLAY EDITOR", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
        float scrub = replay.scrubNormalized();
        if (ImGui::SliderFloat("Timeline", &scrub, 0.0f, 1.0f, "%.2f")) {
            replay.setScrubNormalized(scrub);
        }

        if (ImGui::Button(replay.isPaused() ? "Play" : "Pause", ImVec2(75, 0))) {
            replay.setPaused(!replay.isPaused());
        }
        ImGui::SameLine();
        if (ImGui::Button("0.25x")) replay.setPlaybackSpeed(0.25f);
        ImGui::SameLine();
        if (ImGui::Button("0.5x")) replay.setPlaybackSpeed(0.5f);
        ImGui::SameLine();
        if (ImGui::Button("1.0x")) replay.setPlaybackSpeed(1.0f);
        ImGui::SameLine();
        if (ImGui::Button("Cycle Cam")) camera.cycleMode();
        ImGui::SameLine();
        ImGui::Text("(%s)", camera.modeName());
        ImGui::SameLine();
        if (ImGui::Button("Exit Replay [R]")) {
            actions.toggleReplay = true;
        }
    }
    ImGui::End();
}

void HudOverlay::drawPauseMenu(const WorldData& world,
                               const ChallengeSystem& challenges,
                               PlayerProfile& profile,
                               HudActions& actions) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(680, 520), ImGuiCond_Always);

    if (ImGui::Begin("APEX SKATE 3D — COMMAND CENTER", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTabBar("##MainTabs")) {
            // 1. Districts & Modes
            if (ImGui::BeginTabItem("World & Modes")) {
                ImGui::Text("Game Modes:");
                if (ImGui::Button("Free Skate Session", ImVec2(200, 34))) actions.startFreeSkate = true;
                ImGui::SameLine();
                if (ImGui::Button("2-Minute Score Attack", ImVec2(200, 34))) actions.startTwoMinuteMode = true;
                ImGui::SameLine();
                if (ImGui::Button("Enter Replay [R]", ImVec2(180, 34))) actions.toggleReplay = true;

                ImGui::Separator();
                ImGui::Text("Fast-Travel to Sunset Bay Districts:");
                for (size_t i = 0; i < world.districts.size(); ++i) {
                    const auto& d = world.districts[i];
                    if (ImGui::Button(d.name.c_str(), ImVec2(260, 30))) {
                        actions.teleportDistrictIndex = static_cast<int>(i);
                    }
                    ImGui::SameLine();
                    ImGui::TextWrapped("%s", d.description.c_str());
                }
                ImGui::EndTabItem();
            }

            // 2. Graphics & Atmosphere
            if (ImGui::BeginTabItem("Graphics & Sky")) {
                auto& g = profile.graphics;
                ImGui::SliderFloat("Time of Day (Hours)", &g.timeOfDay, 0.0f, 24.0f, "%.2f h");
                if (ImGui::Button("Dawn (6:30)")) g.timeOfDay = 6.5f;
                ImGui::SameLine();
                if (ImGui::Button("Noon (12:30)")) g.timeOfDay = 12.5f;
                ImGui::SameLine();
                if (ImGui::Button("Golden Hour (16:50)")) g.timeOfDay = 16.8f;
                ImGui::SameLine();
                if (ImGui::Button("Neon Night (22:30)")) g.timeOfDay = 22.5f;

                ImGui::Checkbox("Auto Time-of-Day Cycle", &g.autoCycleTime);
                ImGui::SliderFloat("Wet Asphalt Reflections", &g.wetness, 0.0f, 1.0f);
                ImGui::SliderFloat("HDR Exposure", &g.exposure, 0.5f, 2.0f);
                ImGui::SliderFloat("HDR Bloom Intensity", &g.bloomIntensity, 0.0f, 1.5f);
                ImGui::SliderFloat("Base FOV (deg)", &g.fovDegrees, 55.0f, 95.0f);
                ImGui::Checkbox("Cascaded Shadows (3-Cascade PCF)", &g.enableShadows);
                ImGui::Checkbox("HDR Bloom", &g.enableBloom);
                ImGui::Checkbox("SSAO", &g.enableSSAO);
                ImGui::Checkbox("FXAA Anti-Aliasing", &g.enableFXAA);
                ImGui::Separator();
                ImGui::SliderFloat("Master Volume", &g.masterVolume, 0.0f, 1.0f);
                ImGui::Checkbox("Procedural Synthwave Soundtrack", &g.enableMusic);
                ImGui::EndTabItem();
            }

            // 3. Skater & Board Shop
            if (ImGui::BeginTabItem("Skate Shop")) {
                auto& c = profile.customization;
                const char* deckNames[] = {
                    "Sunset Vaporwave", "Neon Cyberpunk", "Classic Maple",
                    "24K Gold Foil", "Street Graffiti", "Midnight Carbon"
                };
                int ds = static_cast<int>(c.deckStyle);
                if (ImGui::Combo("Deck Graphic", &ds, deckNames, 6)) {
                    c.deckStyle = static_cast<DeckStyle>(ds);
                }
                ImGui::Checkbox("Goofy Stance", &c.goofyStance);
                ImGui::ColorEdit3("Wheel Urethane", &c.wheelColor.x);
                ImGui::ColorEdit3("Truck Alloy", &c.truckColor.x);
                ImGui::ColorEdit3("Hoodie Color", &c.hoodieColor.x);
                ImGui::ColorEdit3("Pants Color", &c.pantsColor.x);
                ImGui::ColorEdit3("Shoes Color", &c.shoeColor.x);
                ImGui::ColorEdit3("Cap Color", &c.hatColor.x);
                ImGui::EndTabItem();
            }

            // 4. Challenges & Career Stats
            if (ImGui::BeginTabItem("Career & Goals")) {
                ImGui::Text("Best Single Combo: %lld", static_cast<long long>(profile.bestSingleCombo));
                ImGui::Text("Best 2-Min Score:  %lld", static_cast<long long>(profile.bestTwoMinuteScore));
                ImGui::Text("Highest Air:       %.1f m", profile.highestAirMeters);
                ImGui::Text("Longest Grind:     %.1f m", profile.longestGrindMeters);
                ImGui::Text("Gaps Discovered:   %zu", profile.discoveredGaps.size());
                ImGui::Separator();
                for (const auto& g : challenges.goals()) {
                    ImGui::TextColored(g.completed ? ImVec4(0.3f, 1.0f, 0.45f, 1.0f) : ImVec4(0.85f, 0.85f, 0.88f, 1.0f),
                                       "[%s] %s — %s", g.completed ? "DONE" : "OPEN", g.title.c_str(), g.description.c_str());
                }
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::Separator();
        if (ImGui::Button("Resume Skating [ESC]", ImVec2(190, 34))) actions.togglePause = true;
        ImGui::SameLine();
        if (ImGui::Button("Save Profile", ImVec2(140, 34))) actions.saveProfile = true;
        ImGui::SameLine();
        if (ImGui::Button("Reset Position", ImVec2(140, 34))) actions.restartRun = true;
        ImGui::SameLine();
        if (ImGui::Button("Quit Game", ImVec2(120, 34))) actions.quitGame = true;
    }
    ImGui::End();
}

} // namespace apex
