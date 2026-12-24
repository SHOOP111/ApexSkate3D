#include "core/ProfileSave.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

namespace apex {

using json = nlohmann::json;

static json vec3ToJson(const glm::vec3& v) {
    return json::array({v.x, v.y, v.z});
}

static glm::vec3 jsonToVec3(const json& j, const glm::vec3& def) {
    if (j.is_array() && j.size() == 3) {
        return glm::vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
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
        {"enableMusic", graphics.enableMusic}
    };

    return j.dump(2);
}

bool PlayerProfile::fromJsonString(const std::string& jsonStr) {
    try {
        json j = json::parse(jsonStr);
        if (j.contains("skaterName")) skaterName = j["skaterName"].get<std::string>();
        if (j.contains("bestSingleCombo")) bestSingleCombo = j["bestSingleCombo"].get<int64_t>();
        if (j.contains("bestTwoMinuteScore")) bestTwoMinuteScore = j["bestTwoMinuteScore"].get<int64_t>();
        if (j.contains("totalCareerScore")) totalCareerScore = j["totalCareerScore"].get<int64_t>();
        if (j.contains("totalTricksLanded")) totalTricksLanded = j["totalTricksLanded"].get<int>();
        if (j.contains("totalDistanceMeters")) totalDistanceMeters = j["totalDistanceMeters"].get<float>();
        if (j.contains("highestAirMeters")) highestAirMeters = j["highestAirMeters"].get<float>();
        if (j.contains("longestGrindMeters")) longestGrindMeters = j["longestGrindMeters"].get<float>();

        discoveredGaps.clear();
        if (j.contains("discoveredGaps") && j["discoveredGaps"].is_array()) {
            for (const auto& g : j["discoveredGaps"]) discoveredGaps.insert(g.get<std::string>());
        }
        completedChallenges.clear();
        if (j.contains("completedChallenges") && j["completedChallenges"].is_array()) {
            for (const auto& c : j["completedChallenges"]) completedChallenges.insert(c.get<std::string>());
        }

        if (j.contains("customization") && j["customization"].is_object()) {
            const auto& c = j["customization"];
            if (c.contains("deckStyle")) {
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
            if (c.contains("goofyStance")) customization.goofyStance = c["goofyStance"].get<bool>();
        }

        if (j.contains("graphics") && j["graphics"].is_object()) {
            const auto& g = j["graphics"];
            if (g.contains("timeOfDay")) graphics.timeOfDay = g["timeOfDay"].get<float>();
            if (g.contains("autoCycleTime")) graphics.autoCycleTime = g["autoCycleTime"].get<bool>();
            if (g.contains("timeCycleSpeed")) graphics.timeCycleSpeed = g["timeCycleSpeed"].get<float>();
            if (g.contains("enableShadows")) graphics.enableShadows = g["enableShadows"].get<bool>();
            if (g.contains("enableBloom")) graphics.enableBloom = g["enableBloom"].get<bool>();
            if (g.contains("enableSSAO")) graphics.enableSSAO = g["enableSSAO"].get<bool>();
            if (g.contains("enableFXAA")) graphics.enableFXAA = g["enableFXAA"].get<bool>();
            if (g.contains("bloomIntensity")) graphics.bloomIntensity = g["bloomIntensity"].get<float>();
            if (g.contains("exposure")) graphics.exposure = g["exposure"].get<float>();
            if (g.contains("fovDegrees")) graphics.fovDegrees = g["fovDegrees"].get<float>();
            if (g.contains("wetness")) graphics.wetness = g["wetness"].get<float>();
            if (g.contains("masterVolume")) graphics.masterVolume = g["masterVolume"].get<float>();
            if (g.contains("enableMusic")) graphics.enableMusic = g["enableMusic"].get<bool>();
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool PlayerProfile::saveToFile(const std::string& path) const {
    std::ofstream ofs(path, std::ios::binary);
    if (!ofs) return false;
    ofs << toJsonString();
    return ofs.good();
}

bool PlayerProfile::loadFromFile(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) return false;
    std::stringstream ss;
    ss << ifs.rdbuf();
    return fromJsonString(ss.str());
}

} // namespace apex
