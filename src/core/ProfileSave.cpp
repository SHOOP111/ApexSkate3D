#include "core/ProfileSave.hpp"
#include "core/MathUtils.hpp"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <cmath>

namespace apex {

using json = nlohmann::json;

static json vec3ToJson(const glm::vec3& v) {
    return json::array({v.x, v.y, v.z});
}

static float sanitizeFloat(float v, float lo, float hi, float def) {
    if (!std::isfinite(v)) return def;
    return clampf(v, lo, hi);
}

static glm::vec3 jsonToVec3(const json& j, const glm::vec3& def) {
    if (j.is_array() && j.size() == 3 &&
        j[0].is_number() && j[1].is_number() && j[2].is_number()) {
        return glm::vec3(
            sanitizeFloat(j[0].get<float>(), 0.0f, 1.0f, def.x),
            sanitizeFloat(j[1].get<float>(), 0.0f, 1.0f, def.y),
            sanitizeFloat(j[2].get<float>(), 0.0f, 1.0f, def.z)
        );
    }
    return def;
}

std::string PlayerProfile::toJsonString() const {
    json j;
    j["skaterName"] = skaterName;
    j["bestSingleCombo"] = bestSingleCombo;
    j["bestTwoMinuteScore"] = bestTwoMinuteScore;
    j["totalCareerScore"] = totalCareerScore;
    j["totalTricksLanded"] = totalTricksLanded;
    j["totalDistanceMeters"] = totalDistanceMeters;
    j["highestAirMeters"] = highestAirMeters;
    j["longestGrindMeters"] = longestGrindMeters;
    j["discoveredGaps"] = std::vector<std::string>(discoveredGaps.begin(), discoveredGaps.end());
    j["completedChallenges"] = std::vector<std::string>(completedChallenges.begin(), completedChallenges.end());

    j["customization"] = {
        {"deckStyle", static_cast<int>(customization.deckStyle)},
        {"wheelColor", vec3ToJson(customization.wheelColor)},
        {"truckColor", vec3ToJson(customization.truckColor)},
        {"hoodieColor", vec3ToJson(customization.hoodieColor)},
        {"pantsColor", vec3ToJson(customization.pantsColor)},
        {"shoeColor", vec3ToJson(customization.shoeColor)},
        {"hatColor", vec3ToJson(customization.hatColor)},
        {"goofyStance", customization.goofyStance}
    };

    j["graphics"] = {
        {"timeOfDay", graphics.timeOfDay},
        {"autoCycleTime", graphics.autoCycleTime},
        {"timeCycleSpeed", graphics.timeCycleSpeed},
        {"enableShadows", graphics.enableShadows},
        {"enableBloom", graphics.enableBloom},
        {"enableSSAO", graphics.enableSSAO},
        {"enableFXAA", graphics.enableFXAA},
        {"bloomIntensity", graphics.bloomIntensity},
        {"exposure", graphics.exposure},
        {"fovDegrees", graphics.fovDegrees},
        {"wetness", graphics.wetness},
        {"masterVolume", graphics.masterVolume},
        {"enableMusic", graphics.enableMusic},
        {"enableCameraShake", graphics.enableCameraShake}
    };

    return j.dump(2);
}

bool PlayerProfile::fromJsonString(const std::string& jsonStr) {
    try {
        json j = json::parse(jsonStr);
        if (!j.is_object()) return false;

        if (j.contains("skaterName") && j["skaterName"].is_string()) {
            skaterName = j["skaterName"].get<std::string>().substr(0, 48);
        }
        if (j.contains("bestSingleCombo") && j["bestSingleCombo"].is_number_integer()) {
            bestSingleCombo = std::max<int64_t>(0, j["bestSingleCombo"].get<int64_t>());
        }
        if (j.contains("bestTwoMinuteScore") && j["bestTwoMinuteScore"].is_number_integer()) {
            bestTwoMinuteScore = std::max<int64_t>(0, j["bestTwoMinuteScore"].get<int64_t>());
        }
        if (j.contains("totalCareerScore") && j["totalCareerScore"].is_number_integer()) {
            totalCareerScore = std::max<int64_t>(0, j["totalCareerScore"].get<int64_t>());
        }
        if (j.contains("totalTricksLanded") && j["totalTricksLanded"].is_number_integer()) {
            totalTricksLanded = std::max(0, j["totalTricksLanded"].get<int>());
        }
        if (j.contains("totalDistanceMeters") && j["totalDistanceMeters"].is_number()) {
            totalDistanceMeters = sanitizeFloat(j["totalDistanceMeters"].get<float>(), 0.0f, 1e9f, 0.0f);
        }
        if (j.contains("highestAirMeters") && j["highestAirMeters"].is_number()) {
            highestAirMeters = sanitizeFloat(j["highestAirMeters"].get<float>(), 0.0f, 1e4f, 0.0f);
        }
        if (j.contains("longestGrindMeters") && j["longestGrindMeters"].is_number()) {
            longestGrindMeters = sanitizeFloat(j["longestGrindMeters"].get<float>(), 0.0f, 1e5f, 0.0f);
        }

        discoveredGaps.clear();
        if (j.contains("discoveredGaps") && j["discoveredGaps"].is_array()) {
            for (const auto& g : j["discoveredGaps"]) {
                if (g.is_string()) discoveredGaps.insert(g.get<std::string>());
            }
        }
        completedChallenges.clear();
        if (j.contains("completedChallenges") && j["completedChallenges"].is_array()) {
            for (const auto& c : j["completedChallenges"]) {
                if (c.is_string()) completedChallenges.insert(c.get<std::string>());
            }
        }

        if (j.contains("customization") && j["customization"].is_object()) {
            const auto& c = j["customization"];
            if (c.contains("deckStyle") && c["deckStyle"].is_number_integer()) {
                int ds = c["deckStyle"].get<int>();
                if (ds >= 0 && ds < static_cast<int>(DeckStyle::Count)) {
                    customization.deckStyle = static_cast<DeckStyle>(ds);
                }
            }
            if (c.contains("wheelColor")) customization.wheelColor = jsonToVec3(c["wheelColor"], customization.wheelColor);
            if (c.contains("truckColor")) customization.truckColor = jsonToVec3(c["truckColor"], customization.truckColor);
            if (c.contains("hoodieColor")) customization.hoodieColor = jsonToVec3(c["hoodieColor"], customization.hoodieColor);
            if (c.contains("pantsColor")) customization.pantsColor = jsonToVec3(c["pantsColor"], customization.pantsColor);
            if (c.contains("shoeColor")) customization.shoeColor = jsonToVec3(c["shoeColor"], customization.shoeColor);
            if (c.contains("hatColor")) customization.hatColor = jsonToVec3(c["hatColor"], customization.hatColor);
            if (c.contains("goofyStance") && c["goofyStance"].is_boolean()) {
                customization.goofyStance = c["goofyStance"].get<bool>();
            }
        }

        if (j.contains("graphics") && j["graphics"].is_object()) {
            const auto& g = j["graphics"];
            if (g.contains("timeOfDay") && g["timeOfDay"].is_number())
                graphics.timeOfDay = sanitizeFloat(g["timeOfDay"].get<float>(), 0.0f, 24.0f, 16.8f);
            if (g.contains("autoCycleTime") && g["autoCycleTime"].is_boolean())
                graphics.autoCycleTime = g["autoCycleTime"].get<bool>();
            if (g.contains("timeCycleSpeed") && g["timeCycleSpeed"].is_number())
                graphics.timeCycleSpeed = sanitizeFloat(g["timeCycleSpeed"].get<float>(), 0.0f, 5.0f, 0.08f);
            if (g.contains("enableShadows") && g["enableShadows"].is_boolean())
                graphics.enableShadows = g["enableShadows"].get<bool>();
            if (g.contains("enableBloom") && g["enableBloom"].is_boolean())
                graphics.enableBloom = g["enableBloom"].get<bool>();
            if (g.contains("enableSSAO") && g["enableSSAO"].is_boolean())
                graphics.enableSSAO = g["enableSSAO"].get<bool>();
            if (g.contains("enableFXAA") && g["enableFXAA"].is_boolean())
                graphics.enableFXAA = g["enableFXAA"].get<bool>();
            if (g.contains("bloomIntensity") && g["bloomIntensity"].is_number())
                graphics.bloomIntensity = sanitizeFloat(g["bloomIntensity"].get<float>(), 0.0f, 2.0f, 0.55f);
            if (g.contains("exposure") && g["exposure"].is_number())
                graphics.exposure = sanitizeFloat(g["exposure"].get<float>(), 0.25f, 3.0f, 1.05f);
            if (g.contains("fovDegrees") && g["fovDegrees"].is_number())
                graphics.fovDegrees = sanitizeFloat(g["fovDegrees"].get<float>(), 45.0f, 110.0f, 68.0f);
            if (g.contains("wetness") && g["wetness"].is_number())
                graphics.wetness = sanitizeFloat(g["wetness"].get<float>(), 0.0f, 1.0f, 0.18f);
            if (g.contains("masterVolume") && g["masterVolume"].is_number())
                graphics.masterVolume = sanitizeFloat(g["masterVolume"].get<float>(), 0.0f, 1.0f, 0.65f);
            if (g.contains("enableMusic") && g["enableMusic"].is_boolean())
                graphics.enableMusic = g["enableMusic"].get<bool>();
            if (g.contains("enableCameraShake") && g["enableCameraShake"].is_boolean())
                graphics.enableCameraShake = g["enableCameraShake"].get<bool>();
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool PlayerProfile::saveToFile(const std::string& path) const {
    std::string tmpPath = path + ".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs) return false;
        ofs << toJsonString();
        ofs.flush();
        if (!ofs.good()) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        // Fallback if target exists on Windows and rename fails across filesystems
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmpPath, path, ec);
        if (ec) {
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }
    return true;
}

bool PlayerProfile::loadFromFile(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    std::stringstream ss;
    ss << ifs.rdbuf();
    return fromJsonString(ss.str());
}

} // namespace apex
