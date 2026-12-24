#pragma once

#include <glm/glm.hpp>
#include <string>
#include <vector>
#include <set>

namespace apex {

enum class DeckStyle : int {
    SunsetVapor = 0,
    NeonCyberpunk = 1,
    ClassicMaple = 2,
    GoldFoil = 3,
    StreetGraffiti = 4,
    MidnightCarbon = 5,
    Count
};

struct GraphicsSettings {
    float timeOfDay = 16.8f;       // Golden hour by default (0..24)
    bool autoCycleTime = false;
    float timeCycleSpeed = 0.08f;
    bool enableShadows = true;
    bool enableBloom = true;
    bool enableSSAO = true;
    bool enableFXAA = true;
    float bloomIntensity = 0.55f;
    float exposure = 1.05f;
    float fovDegrees = 68.0f;
    float wetness = 0.18f;         // Wet asphalt reflection factor
    float masterVolume = 0.65f;
    bool enableMusic = true;
    bool enableCameraShake = true;
};

struct SkaterCustomization {
    DeckStyle deckStyle = DeckStyle::SunsetVapor;
    glm::vec3 wheelColor = glm::vec3(0.95f, 0.35f, 0.15f);
    glm::vec3 truckColor = glm::vec3(0.82f, 0.85f, 0.90f);
    glm::vec3 hoodieColor = glm::vec3(0.14f, 0.45f, 0.82f);
    glm::vec3 pantsColor = glm::vec3(0.15f, 0.16f, 0.19f);
    glm::vec3 shoeColor = glm::vec3(0.92f, 0.92f, 0.94f);
    glm::vec3 hatColor = glm::vec3(0.88f, 0.20f, 0.22f);
    bool goofyStance = false;
};

struct PlayerProfile {
    std::string skaterName = "APEX RIDER";
    int64_t bestSingleCombo = 0;
    int64_t bestTwoMinuteScore = 0;
    int64_t totalCareerScore = 0;
    int totalTricksLanded = 0;
    float totalDistanceMeters = 0.0f;
    float highestAirMeters = 0.0f;
    float longestGrindMeters = 0.0f;
    std::set<std::string> discoveredGaps;
    std::set<std::string> completedChallenges;
    SkaterCustomization customization;
    GraphicsSettings graphics;

    std::string toJsonString() const;
    bool fromJsonString(const std::string& jsonStr);
    bool saveToFile(const std::string& path) const;
    bool loadFromFile(const std::string& path);
};

} // namespace apex
