#include "game/TrickSystem.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>
#include <sstream>

namespace apex {

void TrickSystem::resetSession() {
    m_totalScore = 0;
    m_bestCombo = 0;
    m_tricksLanded = 0;
    m_comboBasePoints = 0.0;
    m_multiplier = 0;
    m_apexFlow = 0.0f;
    m_comboTricks.clear();
    m_repeatCount.clear();
    m_latestTrickName.clear();
    m_banners.clear();
}

void TrickSystem::update(float dt) {
    // Slowly decay Apex Flow when not actively comboing
    if (m_comboTricks.empty() && m_apexFlow > 0.0f) {
        m_apexFlow = std::max(0.0f, m_apexFlow - dt * 2.2f);
    }
    for (auto it = m_banners.begin(); it != m_banners.end();) {
        it->timer -= dt;
        if (it->timer <= 0.0f) it = m_banners.erase(it);
        else ++it;
    }
}

void TrickSystem::addTrick(const std::string& name, int basePoints, TrickCategory /*cat*/, bool isSwitch, bool isSpecial) {
    int& count = m_repeatCount[name];
    count++;

    // Stale trick decay: 100%, 75%, 50%, 30%, 15%
    float staleFactor = 1.0f;
    if (count == 2) staleFactor = 0.75f;
    else if (count == 3) staleFactor = 0.50f;
    else if (count == 4) staleFactor = 0.30f;
    else if (count >= 5) staleFactor = 0.15f;

    float switchMult = isSwitch ? 1.2f : 1.0f;
    double pts = static_cast<double>(basePoints) * staleFactor * switchMult;

    std::string displayName = isSwitch ? ("Switch " + name) : name;
    m_comboTricks.push_back(displayName);
    m_latestTrickName = displayName;
    m_comboBasePoints += pts;
    m_multiplier++;

    float flowGain = isSpecial ? 18.0f : clampf(static_cast<float>(basePoints) / 90.0f, 4.0f, 16.0f);
    m_apexFlow = clampf(m_apexFlow + flowGain, 0.0f, 100.0f);

    if (isSpecial) {
        m_banners.push_back({"SPECIAL: " + displayName, static_cast<int64_t>(pts), false, false, true, 2.5f});
    }
}

void TrickSystem::addContinuousPoints(float pointsPerSec, float dt) {
    if (m_multiplier == 0) return;
    m_comboBasePoints += static_cast<double>(pointsPerSec) * static_cast<double>(dt);
    m_apexFlow = clampf(m_apexFlow + dt * 6.5f, 0.0f, 100.0f);
}

void TrickSystem::applyAirSpinBonus(int spinDegrees, bool frontside) {
    int snapped = (spinDegrees / 180) * 180;
    if (snapped < 180) return;
    std::string prefix = (frontside ? "FS " : "BS ") + std::to_string(snapped);
    int bonus = (snapped / 180) * 250;
    if (!m_comboTricks.empty()) {
        m_comboTricks.back() = prefix + " " + m_comboTricks.back();
        m_latestTrickName = m_comboTricks.back();
        m_comboBasePoints += bonus;
    } else {
        addTrick(prefix + " Ollie", 200 + bonus, TrickCategory::Air);
    }
}

void TrickSystem::triggerGap(const std::string& gapName, int bonusPoints) {
    addTrick("GAP: " + gapName, bonusPoints, TrickCategory::Gap);
    m_banners.push_back({gapName, bonusPoints, false, true, false, 3.0f});
}

int64_t TrickSystem::bankCombo(bool cleanLanding) {
    if (m_comboTricks.empty()) return 0;
    double cleanMult = cleanLanding ? 1.10 : 1.0;
    int64_t awarded = static_cast<int64_t>(m_comboBasePoints * cleanMult) * m_multiplier;
    m_totalScore += awarded;
    m_tricksLanded += m_multiplier;
    if (awarded > m_bestCombo) m_bestCombo = awarded;

    std::string msg = cleanLanding ? "CLEAN COMBO!" : "COMBO LANDED!";
    if (awarded >= 25000) msg = "LEGENDARY APEX COMBO!";
    else if (awarded >= 10000) msg = "INSANE COMBO!";

    m_banners.push_back({msg, awarded, false, false, awarded >= 25000, 2.8f});

    m_comboTricks.clear();
    m_repeatCount.clear();
    m_comboBasePoints = 0.0;
    m_multiplier = 0;
    return awarded;
}

void TrickSystem::bailCombo() {
    if (!m_comboTricks.empty()) {
        int64_t lost = currentComboTotal();
        m_banners.push_back({"BAILED!", -lost, true, false, false, 2.5f});
    }
    m_comboTricks.clear();
    m_repeatCount.clear();
    m_comboBasePoints = 0.0;
    m_multiplier = 0;
    m_apexFlow = std::max(0.0f, m_apexFlow - 35.0f);
}

TrickEntry TrickSystem::lookupFlipTrick(int dirX, int dirZ, bool specialReady) {
    if (specialReady && dirZ > 0 && dirX != 0) {
        return {"Supernova 360 Flip", 3500, TrickCategory::Special, true};
    }
    if (specialReady && dirZ < 0) {
        return {"Miracle Whip", 3200, TrickCategory::Special, true};
    }
    if (dirX < 0 && dirZ == 0) return {"Kickflip", 450, TrickCategory::Flip, false};
    if (dirX > 0 && dirZ == 0) return {"Heelflip", 450, TrickCategory::Flip, false};
    if (dirX == 0 && dirZ > 0) return {"Impossible", 750, TrickCategory::Flip, false};
    if (dirX == 0 && dirZ < 0) return {"Pop Shuvit", 400, TrickCategory::Flip, false};
    if (dirX < 0 && dirZ < 0)  return {"360 Flip", 950, TrickCategory::Flip, false};
    if (dirX > 0 && dirZ < 0)  return {"Laser Flip", 950, TrickCategory::Flip, false};
    if (dirX < 0 && dirZ > 0)  return {"Hardflip", 850, TrickCategory::Flip, false};
    if (dirX > 0 && dirZ > 0)  return {"Inward Heelflip", 850, TrickCategory::Flip, false};
    return {"Kickflip", 450, TrickCategory::Flip, false};
}

TrickEntry TrickSystem::lookupGrabTrick(int dirX, int dirZ, bool specialReady) {
    if (specialReady && dirZ > 0) {
        return {"Christ Air", 3000, TrickCategory::Special, true};
    }
    if (dirX < 0 && dirZ == 0) return {"Melon", 500, TrickCategory::Grab, false};
    if (dirX > 0 && dirZ == 0) return {"Indy", 500, TrickCategory::Grab, false};
    if (dirX == 0 && dirZ > 0) return {"Nosegrab", 550, TrickCategory::Grab, false};
    if (dirX == 0 && dirZ < 0) return {"Tailgrab", 550, TrickCategory::Grab, false};
    if (dirX < 0 && dirZ > 0)  return {"Method Air", 850, TrickCategory::Grab, false};
    if (dirX > 0 && dirZ > 0)  return {"Japan Air", 800, TrickCategory::Grab, false};
    if (dirX < 0 && dirZ < 0)  return {"Benihana", 750, TrickCategory::Grab, false};
    if (dirX > 0 && dirZ < 0)  return {"Rocket Air", 800, TrickCategory::Grab, false};
    return {"Mute Grab", 500, TrickCategory::Grab, false};
}

TrickEntry TrickSystem::lookupGrindTrick(int dirX, int dirZ, float approachCos, bool specialReady) {
    if (specialReady && dirZ < 0 && dirX != 0) {
        return {"Darkslide", 2800, TrickCategory::Special, true};
    }
    // Perpendicular approach favors boardslide/lipslide
    if (std::abs(approachCos) < 0.45f) {
        if (dirZ > 0) return {"Noseblunt Slide", 1100, TrickCategory::Grind, false};
        if (dirZ < 0) return {"Bluntslide", 1050, TrickCategory::Grind, false};
        return (dirX >= 0) ? TrickEntry{"BS Boardslide", 650, TrickCategory::Grind, false}
                           : TrickEntry{"FS Lipslide", 700, TrickCategory::Grind, false};
    }
    if (dirZ > 0 && dirX == 0) return {"Nosegrind", 600, TrickCategory::Grind, false};
    if (dirZ < 0 && dirX == 0) return {"5-0 Grind", 600, TrickCategory::Grind, false};
    if (dirZ > 0 && dirX < 0)  return {"Crooked Grind", 750, TrickCategory::Grind, false};
    if (dirZ > 0 && dirX > 0)  return {"Overcrook", 800, TrickCategory::Grind, false};
    if (dirZ < 0 && dirX < 0)  return {"Smith Grind", 750, TrickCategory::Grind, false};
    if (dirZ < 0 && dirX > 0)  return {"Feeble Grind", 750, TrickCategory::Grind, false};
    return {"50-50 Grind", 500, TrickCategory::Grind, false};
}

std::string TrickSystem::buildComboString() const {
    if (m_comboTricks.empty()) return "";
    std::ostringstream oss;
    size_t start = (m_comboTricks.size() > 5) ? (m_comboTricks.size() - 5) : 0;
    if (start > 0) oss << "... + ";
    for (size_t i = start; i < m_comboTricks.size(); ++i) {
        if (i > start) oss << " + ";
        oss << m_comboTricks[i];
    }
    return oss.str();
}

} // namespace apex
