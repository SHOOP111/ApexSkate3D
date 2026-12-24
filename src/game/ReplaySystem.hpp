#pragma once

#include "game/SkaterPose.hpp"
#include <vector>
#include <string>

namespace apex {

struct ReplayFrame {
    SkaterPoseSnapshot pose;
    float speedKmh = 0.0f;
    std::string activeTrickText;
};

class ReplaySystem {
public:
    explicit ReplaySystem(size_t maxFrames = 1800); // 30s at 60Hz

    void clear();
    void recordFrame(const ReplayFrame& frame);

    void enterReplay();
    void exitReplay();
    bool isReplaying() const { return m_replaying; }

    void updatePlayback(float dt);
    void setScrubNormalized(float t);
    float scrubNormalized() const;

    void setPaused(bool p) { m_paused = p; }
    bool isPaused() const { return m_paused; }
    void setPlaybackSpeed(float s);
    float playbackSpeed() const { return m_playbackSpeed; }

    const ReplayFrame& currentFrame() const;
    ReplayFrame interpolatedFrame() const;
    size_t frameCount() const { return m_frames.size(); }

private:
    std::vector<ReplayFrame> m_frames;
    size_t m_maxFrames = 1800;
    size_t m_writeHead = 0;
    bool m_wrapped = false;

    bool m_replaying = false;
    bool m_paused = false;
    float m_playbackSpeed = 0.5f;
    float m_playCursor = 0.0f;
    ReplayFrame m_dummy{};
};

} // namespace apex
