#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

namespace apex {

struct AudioTelemetry {
    float speed = 0.0f;
    bool grounded = true;
    bool grinding = false;
    bool powersliding = false;
    bool airborne = false;
    uint8_t surfaceType = 0; // 0=concrete, 1=asphalt, 2=wood, 3=metal, 4=grass
    float masterVolume = 0.65f;
    bool enableMusic = true;
};

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    bool init(bool headless = false);
    void shutdown();

    void updateTelemetry(const AudioTelemetry& t);
    void playOlliePop();
    void playLandingThud(float impactSpeed);
    void playTrickChime(bool special = false);
    void playComboBank(bool big = false);
    void playRailClank();
    void playSpeedBoost();
    void playCollectiblePickup();
    void playBailCrash();

    // Generates stereo float32 frames (also directly unit-testable without audio hardware!)
    void renderSamples(float* outInterleavedStereo, uint32_t frameCount, uint32_t sampleRate);

    bool isDeviceActive() const { return m_deviceActive; }

private:
    struct Impl;
    Impl* m_impl = nullptr;
    bool m_deviceActive = false;

    std::atomic<float> m_speed{0.0f};
    std::atomic<bool> m_grounded{true};
    std::atomic<bool> m_grinding{false};
    std::atomic<bool> m_powersliding{false};
    std::atomic<uint8_t> m_surfaceType{0};
    std::atomic<float> m_masterVol{0.65f};
    std::atomic<bool> m_enableMusic{true};

    // One-shot sound triggers
    std::atomic<float> m_popEnv{0.0f};
    std::atomic<float> m_thudEnv{0.0f};
    std::atomic<float> m_chimeEnv{0.0f};
    std::atomic<float> m_chimeFreq{587.33f};
    std::atomic<float> m_clankEnv{0.0f};
    std::atomic<float> m_boostEnv{0.0f};
    std::atomic<float> m_pickupEnv{0.0f};
    std::atomic<float> m_bailEnv{0.0f};

    // DSP oscillator & filter state
    uint32_t m_rngState = 0x12345678u;
    float m_lpState = 0.0f;
    float m_bpState1 = 0.0f;
    float m_bpState2 = 0.0f;
    float m_sPop = 0.0f;
    float m_sThud = 0.0f;
    float m_sChime = 0.0f;
    float m_sChimeFreq = 587.33f;
    float m_sClank = 0.0f;
    float m_sBoost = 0.0f;
    float m_sPickup = 0.0f;
    float m_sBail = 0.0f;
    double m_musicTime = 0.0;
    double m_phaseBass = 0.0;
    double m_phasePad[3] = {0.0, 0.0, 0.0};
    double m_phaseChime = 0.0;
    double m_phasePickup = 0.0;
    double m_phaseGrind = 0.0;
    double m_seamAccum = 0.0;
};

} // namespace apex
