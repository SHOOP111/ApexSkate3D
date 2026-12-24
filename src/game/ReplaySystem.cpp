#include "game/ReplaySystem.hpp"
#include "core/MathUtils.hpp"
#include <algorithm>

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

void ReplaySystem::updatePlayback(float dt) {
    if (!m_replaying || m_paused || m_frames.empty()) return;
    m_playCursor += dt * 60.0f * m_playbackSpeed;
    float maxIdx = static_cast<float>(m_frames.size() - 1);
    if (m_playCursor > maxIdx) {
        m_playCursor = 0.0f; // Loop highlight
    }
}

void ReplaySystem::setScrubNormalized(float t) {
    if (m_frames.empty()) return;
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

} // namespace apex
