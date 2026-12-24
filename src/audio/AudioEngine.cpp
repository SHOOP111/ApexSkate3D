#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#include "audio/AudioEngine.hpp"
#include "core/MathUtils.hpp"
#include <cmath>
#include <algorithm>

namespace apex {

struct AudioEngine::Impl {
    ma_device device{};
    bool initialized = false;
};

static void audioDataCallback(ma_device* pDevice, void* pOutput, const void* /*pInput*/, ma_uint32 frameCount) {
    auto* engine = static_cast<AudioEngine*>(pDevice->pUserData);
    if (engine && pOutput) {
        engine->renderSamples(static_cast<float*>(pOutput), frameCount, pDevice->sampleRate);
    }
}

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::init(bool headless) {
    if (headless) {
        m_deviceActive = false;
        return true;
    }
    m_impl = new Impl();
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = 44100;
    cfg.dataCallback = audioDataCallback;
    cfg.pUserData = this;

    if (ma_device_init(nullptr, &cfg, &m_impl->device) != MA_SUCCESS) {
        delete m_impl;
        m_impl = nullptr;
        m_deviceActive = false;
        return false;
    }
    if (ma_device_start(&m_impl->device) != MA_SUCCESS) {
        ma_device_uninit(&m_impl->device);
        delete m_impl;
        m_impl = nullptr;
        m_deviceActive = false;
        return false;
    }
    m_impl->initialized = true;
    m_deviceActive = true;
    return true;
}

void AudioEngine::shutdown() {
    if (m_impl) {
        if (m_impl->initialized) {
            ma_device_uninit(&m_impl->device);
        }
        delete m_impl;
        m_impl = nullptr;
    }
    m_deviceActive = false;
}

void AudioEngine::updateTelemetry(const AudioTelemetry& t) {
    m_speed.store(t.speed, std::memory_order_relaxed);
    m_grounded.store(t.grounded, std::memory_order_relaxed);
    m_grinding.store(t.grinding, std::memory_order_relaxed);
    m_powersliding.store(t.powersliding, std::memory_order_relaxed);
    m_surfaceType.store(t.surfaceType, std::memory_order_relaxed);
    m_masterVol.store(clampf(t.masterVolume, 0.0f, 1.0f), std::memory_order_relaxed);
    m_enableMusic.store(t.enableMusic, std::memory_order_relaxed);
}

void AudioEngine::playOlliePop() {
    m_popEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playLandingThud(float impactSpeed) {
    m_thudEnv.store(clampf(impactSpeed / 10.0f, 0.3f, 1.0f), std::memory_order_release);
}

void AudioEngine::playTrickChime(bool special) {
    m_chimeFreq.store(special ? 880.0f : 659.25f, std::memory_order_relaxed);
    m_chimeEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playComboBank(bool big) {
    m_chimeFreq.store(big ? 1046.5f : 783.99f, std::memory_order_relaxed);
    m_chimeEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playRailClank() {
    m_clankEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playSpeedBoost() {
    m_boostEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playCollectiblePickup() {
    m_pickupEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::playBailCrash() {
    m_bailEnv.store(1.0f, std::memory_order_release);
}

void AudioEngine::renderSamples(float* out, uint32_t frameCount, uint32_t sampleRate) {
    if (!out || frameCount == 0) return;

    float sr = static_cast<float>(std::max(sampleRate, 8000u));
    float invSr = 1.0f / sr;

    float spd = m_speed.load(std::memory_order_relaxed);
    bool grounded = m_grounded.load(std::memory_order_relaxed);
    bool grinding = m_grinding.load(std::memory_order_relaxed);
    bool powerslide = m_powersliding.load(std::memory_order_relaxed);
    uint8_t surface = m_surfaceType.load(std::memory_order_relaxed);
    float vol = m_masterVol.load(std::memory_order_relaxed);
    bool musicOn = m_enableMusic.load(std::memory_order_relaxed);

    float popE = m_popEnv.exchange(0.0f, std::memory_order_acquire);
    float thudE = m_thudEnv.exchange(0.0f, std::memory_order_acquire);
    float chimeE = m_chimeEnv.exchange(0.0f, std::memory_order_acquire);
    float clankE = m_clankEnv.exchange(0.0f, std::memory_order_acquire);
    float boostE = m_boostEnv.exchange(0.0f, std::memory_order_acquire);
    float pickupE = m_pickupEnv.exchange(0.0f, std::memory_order_acquire);
    float bailE = m_bailEnv.exchange(0.0f, std::memory_order_acquire);

    if (popE > 0.0f) m_sPop = std::max(m_sPop, popE);
    if (thudE > 0.0f) m_sThud = std::max(m_sThud, thudE);
    if (chimeE > 0.0f) {
        m_sChime = std::max(m_sChime, chimeE);
        m_sChimeFreq = m_chimeFreq.load(std::memory_order_relaxed);
    }
    if (clankE > 0.0f) m_sClank = std::max(m_sClank, clankE);
    if (boostE > 0.0f) m_sBoost = std::max(m_sBoost, boostE);
    if (pickupE > 0.0f) m_sPickup = std::max(m_sPickup, pickupE);
    if (bailE > 0.0f) m_sBail = std::max(m_sBail, bailE);

    // Precompute sample-rate-invariant filter coefficients & envelope decay multipliers ONCE per buffer!
    const float lpAlpha = 1.0f - std::exp(-TWO_PI * 420.0f * invSr);
    const float bpAlpha = 1.0f - std::exp(-TWO_PI * 2200.0f * invSr);
    const float popDecay = std::exp(-28.0f * invSr);
    const float thudDecay = std::exp(-16.0f * invSr);
    const float chimeDecay = std::exp(-5.5f * invSr);
    const float clankDecay = std::exp(-22.0f * invSr);
    const float boostDecay = std::exp(-3.2f * invSr);
    const float pickupDecay = std::exp(-3.8f * invSr);
    const float bailDecay = std::exp(-7.0f * invSr);

    // Chill synthwave chord progression (Am7 - Fmaj7 - Cmaj7 - G6)
    static constexpr float kBassNotes[4] = {110.0f, 87.31f, 130.81f, 98.0f};
    static constexpr float kPadNotes[4][3] = {
        {220.0f, 261.63f, 329.63f},
        {174.61f, 220.0f, 261.63f},
        {261.63f, 329.63f, 392.0f},
        {196.0f, 246.94f, 329.63f}
    };

    const float surfRoughness = (surface == 1) ? 1.25f : ((surface == 2) ? 0.65f : ((surface == 4) ? 0.45f : 1.0f));
    const double seamSpacing = (surface == 0) ? 3.2 : ((surface == 2) ? 5.0 : 99.0);

    for (uint32_t i = 0; i < frameCount; ++i) {
        // Fast xorshift white noise
        m_rngState ^= m_rngState << 13;
        m_rngState ^= m_rngState >> 17;
        m_rngState ^= m_rngState << 5;
        float white = (static_cast<float>(m_rngState & 0xFFFFu) / 32768.0f) - 1.0f;

        // Low-pass filtered rolling rumble (sample-rate invariant)
        m_lpState += lpAlpha * (white - m_lpState);
        float sampleL = 0.0f;
        float sampleR = 0.0f;

        // 1. Urethane wheels rolling + concrete sidewalk expansion joint clicks
        if (grounded && spd > 0.4f) {
            float rollGain = clampf(spd / 20.0f, 0.0f, 1.0f) * 0.22f * surfRoughness;
            float rumble = m_lpState * rollGain;
            m_seamAccum += static_cast<double>(spd) * static_cast<double>(invSr);
            float click = 0.0f;
            if (m_seamAccum > seamSpacing) {
                m_seamAccum = std::fmod(m_seamAccum, seamSpacing);
                click = 0.28f * rollGain;
            }
            sampleL += rumble + click;
            sampleR += rumble + click;
        }

        // 2. Metallic rail grind screech
        if (grinding) {
            m_phaseGrind += static_cast<double>(920.0f + spd * 28.0f) * static_cast<double>(invSr);
            if (m_phaseGrind >= 1.0) m_phaseGrind -= std::floor(m_phaseGrind);
            float saw = static_cast<float>(2.0 * m_phaseGrind - 1.0);
            float metal = (saw * 0.35f + white * 0.65f) * 0.16f;
            sampleL += metal;
            sampleR += metal * 0.92f;
        }

        // 3. Powerslide urethane screech
        if (powerslide) {
            m_bpState1 += bpAlpha * (white - m_bpState1);
            m_bpState2 += bpAlpha * (m_bpState1 - m_bpState2);
            float screech = (m_bpState1 - m_bpState2) * 0.55f;
            sampleL += screech;
            sampleR += screech;
        }

        // 4. Wind rush at high speed
        if (spd > 14.0f) {
            float windGain = clampf((spd - 14.0f) / 24.0f, 0.0f, 1.0f) * 0.12f;
            sampleL += m_lpState * windGain;
            sampleR += m_lpState * windGain;
        }

        // 5. One-shot SFX: Ollie Pop, Landing Thud, Trick Chime, Rail Clank, Speed Boost, Pickup, Bail
        if (m_sPop > 0.001f) {
            float popSig = (white * 0.7f + std::sin(m_sPop * 42.0f) * 0.5f) * m_sPop * 0.45f;
            sampleL += popSig; sampleR += popSig;
            m_sPop *= popDecay;
        }
        if (m_sThud > 0.001f) {
            float thudSig = std::sin(m_sThud * 18.0f) * m_sThud * 0.52f + m_lpState * m_sThud * 0.35f;
            sampleL += thudSig; sampleR += thudSig;
            m_sThud *= thudDecay;
        }
        if (m_sChime > 0.001f) {
            m_phaseChime += static_cast<double>(m_sChimeFreq) * static_cast<double>(invSr);
            if (m_phaseChime >= 1.0) m_phaseChime -= std::floor(m_phaseChime);
            float ph = static_cast<float>(m_phaseChime * TWO_PI);
            float chimeSig = (std::sin(ph) + 0.4f * std::sin(ph * 1.5f)) * m_sChime * 0.22f;
            sampleL += chimeSig; sampleR += chimeSig;
            m_sChime *= chimeDecay;
        }
        if (m_sClank > 0.001f) {
            float clankSig = (std::sin(m_sClank * 115.0f) * 0.6f + white * 0.4f) * m_sClank * 0.38f;
            sampleL += clankSig; sampleR += clankSig * 0.94f;
            m_sClank *= clankDecay;
        }
        if (m_sBoost > 0.001f) {
            float sweep = std::sin((1.0f - m_sBoost) * 65.0f) * m_sBoost * 0.28f + m_lpState * m_sBoost * 0.25f;
            sampleL += sweep; sampleR += sweep;
            m_sBoost *= boostDecay;
        }
        if (m_sPickup > 0.001f) {
            float arpFreq = (m_sPickup > 0.66f) ? 587.33f : ((m_sPickup > 0.33f) ? 880.0f : 1174.66f);
            m_phasePickup += static_cast<double>(arpFreq) * static_cast<double>(invSr);
            if (m_phasePickup >= 1.0) m_phasePickup -= std::floor(m_phasePickup);
            float sig = std::sin(static_cast<float>(m_phasePickup * TWO_PI)) * m_sPickup * 0.26f;
            sampleL += sig; sampleR += sig;
            m_sPickup *= pickupDecay;
        }
        if (m_sBail > 0.001f) {
            float bailSig = (white * 0.6f + m_lpState * 0.8f) * m_sBail * 0.5f;
            sampleL += bailSig; sampleR += bailSig;
            m_sBail *= bailDecay;
        }

        // 6. Optional procedural chill sunset synthwave groove (wrapped phase accumulators = zero drift!)
        if (musicOn) {
            m_musicTime += static_cast<double>(invSr);
            if (m_musicTime >= 9.6) m_musicTime -= 9.6;
            int bar = std::clamp(static_cast<int>(m_musicTime / 2.4), 0, 3);
            double beatFrac = std::fmod(m_musicTime, 0.6) / 0.6;
            float bassEnv = static_cast<float>(std::exp(-beatFrac * 4.5));

            m_phaseBass += static_cast<double>(kBassNotes[bar]) * static_cast<double>(invSr);
            if (m_phaseBass >= 1.0) m_phaseBass -= 1.0;
            float bass = std::sin(static_cast<float>(m_phaseBass * TWO_PI)) * bassEnv * 0.09f;

            float pad = 0.0f;
            for (int n = 0; n < 3; ++n) {
                m_phasePad[n] += static_cast<double>(kPadNotes[bar][n]) * static_cast<double>(invSr);
                if (m_phasePad[n] >= 1.0) m_phasePad[n] -= 1.0;
                pad += std::sin(static_cast<float>(m_phasePad[n] * TWO_PI)) * 0.022f;
            }
            sampleL += bass + pad;
            sampleR += bass + pad * 0.95f;
        }

        // Soft clip limiter
        out[i * 2 + 0] = std::tanh(sampleL * vol);
        out[i * 2 + 1] = std::tanh(sampleR * vol);
    }
}

} // namespace apex
