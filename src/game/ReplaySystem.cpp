#include "game/ReplaySystem.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>
#include <cmath>

namespace apex {

ReplaySystem::ReplaySystem(size_t maxFrames) : m_maxFrames(std::max<size_t>(maxFrames, 60)) {
    m_frames.reserve(m_maxFrames);
}

void ReplaySystem::clear() {
    m_frames.clear();
    m_writeHead = 0;
    m_wrapped = false;
    m_replaying = false;
    m_playCursor = 0.0f;
}

void ReplaySystem::recordFrame(const ReplayFrame& frame) {
    if (m_replaying) return;
    if (m_frames.size() < m_maxFrames) {
        m_frames.push_back(frame);
        m_writeHead = m_frames.size() % m_maxFrames;
    } else {
        m_frames[m_writeHead] = frame;
        m_writeHead = (m_writeHead + 1) % m_maxFrames;
        m_wrapped = true;
    }
}

void ReplaySystem::enterReplay() {
    if (m_frames.empty()) return;
    m_replaying = true;
    m_paused = false;
    // Start 5 seconds before the end for instant highlight replay!
    float total = static_cast<float>(m_frames.size());
    m_playCursor = std::max(0.0f, total - 300.0f);
}

void ReplaySystem::exitReplay() {
    m_replaying = false;
}

void ReplaySystem::setPlaybackSpeed(float s) {
    if (!std::isfinite(s)) return;
    m_playbackSpeed = clampf(s, 0.05f, 4.0f);
}

void ReplaySystem::updatePlayback(float dt) {
    if (!m_replaying || m_paused || m_frames.empty() || !std::isfinite(dt) || dt <= 0.0f) return;
    m_playCursor += dt * 60.0f * m_playbackSpeed;
    float maxIdx = static_cast<float>(m_frames.size() - 1);
    if (m_playCursor > maxIdx) {
        m_playCursor = 0.0f; // Loop highlight
    }
}

void ReplaySystem::setScrubNormalized(float t) {
    if (m_frames.empty() || !std::isfinite(t)) return;
    m_playCursor = clampf(t, 0.0f, 1.0f) * static_cast<float>(m_frames.size() - 1);
}

float ReplaySystem::scrubNormalized() const {
    if (m_frames.size() <= 1) return 0.0f;
    return clampf(m_playCursor / static_cast<float>(m_frames.size() - 1), 0.0f, 1.0f);
}

const ReplayFrame& ReplaySystem::currentFrame() const {
    if (m_frames.empty()) return m_dummy;
    size_t logicalIdx = static_cast<size_t>(clampf(m_playCursor, 0.0f, static_cast<float>(m_frames.size() - 1)));
    size_t physicalIdx = m_wrapped ? ((m_writeHead + logicalIdx) % m_frames.size()) : logicalIdx;
    return m_frames[physicalIdx];
}

ReplayFrame ReplaySystem::interpolatedFrame() const {
    if (m_frames.empty()) return m_dummy;
    float maxIdx = static_cast<float>(m_frames.size() - 1);
    float cursor = clampf(m_playCursor, 0.0f, maxIdx);
    size_t i0 = static_cast<size_t>(std::floor(cursor));
    size_t i1 = std::min(i0 + 1, m_frames.size() - 1);
    float alpha = cursor - static_cast<float>(i0);

    auto getPhys = [&](size_t logical) -> const ReplayFrame& {
        size_t phys = m_wrapped ? ((m_writeHead + logical) % m_frames.size()) : logical;
        return m_frames[phys];
    };

    const ReplayFrame& f0 = getPhys(i0);
    if (i0 == i1 || alpha < 1e-4f) return f0;
    const ReplayFrame& f1 = getPhys(i1);

    // Don't interpolate across teleports
    if (glm::distance(f0.pose.position, f1.pose.position) > 5.0f) {
        return f0;
    }

    ReplayFrame out = f0;
    out.pose.position = glm::mix(f0.pose.position, f1.pose.position, alpha);
    out.pose.forward = safeNormalize(glm::mix(f0.pose.forward, f1.pose.forward, alpha), f0.pose.forward);
    out.pose.up = safeNormalize(glm::mix(f0.pose.up, f1.pose.up, alpha), f0.pose.up);
    out.pose.boardSpinEuler = glm::mix(f0.pose.boardSpinEuler, f1.pose.boardSpinEuler, alpha);
    out.pose.leanAngle = lerpf(f0.pose.leanAngle, f1.pose.leanAngle, alpha);
    out.pose.crouchFactor = lerpf(f0.pose.crouchFactor, f1.pose.crouchFactor, alpha);
    out.pose.pushPhase = lerpf(f0.pose.pushPhase, f1.pose.pushPhase, alpha);
    out.pose.wheelSpin = lerpf(f0.pose.wheelSpin, f1.pose.wheelSpin, alpha);
    out.pose.balance = lerpf(f0.pose.balance, f1.pose.balance, alpha);
    out.pose.bailTimer = lerpf(f0.pose.bailTimer, f1.pose.bailTimer, alpha);
    out.speedKmh = lerpf(f0.speedKmh, f1.speedKmh, alpha);
    return out;
}

} // namespace apex
