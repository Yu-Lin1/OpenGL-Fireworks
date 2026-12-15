#include "Audio.h"
#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace fw {
namespace {
constexpr ma_uint32 kSampleRate = 44100;
constexpr double kTwoPi = 6.28318530717958647692;

float hashNoise(std::uint32_t& state) {
    state = state * 1664525u + 1013904223u;
    return static_cast<float>(static_cast<std::int32_t>(state)) / 2147483648.0f;
}

std::vector<float> generateLaunchPcm() {
    constexpr double duration = 0.85;
    const std::size_t frames = static_cast<std::size_t>(kSampleRate * duration);
    std::vector<float> pcm(frames, 0.0f);
    std::uint32_t rng = 0x12345678u;
    double phase = 0.0;
    float lpNoise = 0.0f;
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / kSampleRate;
        const double u = t / duration;
        const double freq = 380.0 + 1350.0 * std::pow(u, 1.35);
        phase += kTwoPi * freq / kSampleRate;

        const float raw = hashNoise(rng);
        lpNoise = lpNoise * 0.78f + raw * 0.22f;

        const float attack = static_cast<float>(std::min(1.0, t / 0.04));
        const float decay = static_cast<float>(std::pow(1.0 - u, 1.4));
        const float whistle = static_cast<float>(std::sin(phase)) * 0.28f;
        const float whoosh = lpNoise * 0.45f;
        pcm[i] = std::clamp((whistle + whoosh) * attack * decay, -0.95f, 0.95f);
    }
    return pcm;
}

std::vector<float> generateExplosionPcm(bool secondary) {
    const double duration = secondary ? 0.90 : 1.45;
    const std::size_t frames = static_cast<std::size_t>(kSampleRate * duration);
    std::vector<float> pcm(frames, 0.0f);
    std::uint32_t rng = secondary ? 0x9E3779B9u : 0xA5A5F00Du;
    double bassPhase = 0.0;
    float bp = 0.0f;
    float crackleEnv = 0.0f;
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / kSampleRate;
        const double bassFreq = (secondary ? 150.0 : 105.0) * std::exp(-t * 6.0) + (secondary ? 48.0 : 28.0);
        bassPhase += kTwoPi * bassFreq / kSampleRate;
        const float boom = static_cast<float>(std::sin(bassPhase) * std::exp(-t * (secondary ? 7.5 : 4.2)));

        const float white = hashNoise(rng);
        bp = bp * (secondary ? 0.45f : 0.68f) + white * (secondary ? 0.55f : 0.32f);
        const float blast = bp * static_cast<float>(std::exp(-t * (secondary ? 5.2 : 3.1)));

        if (i % (secondary ? 210u : 340u) == 0 && (rng & 3u) == 0u) {
            crackleEnv = 0.55f * static_cast<float>(std::exp(-t * 1.8));
        }
        crackleEnv *= 0.992f;
        const float crackle = white * crackleEnv;

        const float attack = static_cast<float>(std::min(1.0, t / 0.008));
        const float sample = (boom * 0.65f + blast * 0.55f + crackle * 0.45f) * attack;
        pcm[i] = std::clamp(sample, -0.95f, 0.95f);
    }
    return pcm;
}

std::vector<float> generateAmbientBgmPcm() {
    constexpr double duration = 12.0;
    const std::size_t frames = static_cast<std::size_t>(kSampleRate * duration);
    std::vector<float> pcm(frames, 0.0f);

    // Frequencies quantized to exact integer cycles over 12s for seamless looping.
    const std::array<double, 4> padFreqs{130.81, 196.00, 246.94, 293.66};
    const std::array<double, 6> chimeFreqs{523.25, 587.33, 659.25, 783.99, 880.00, 1046.50};

    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / kSampleRate;
        double pad = 0.0;
        for (std::size_t k = 0; k < padFreqs.size(); ++k) {
            const double cycles = std::round(padFreqs[k] * duration);
            const double freq = cycles / duration;
            const double lfo = 0.65 + 0.35 * std::sin(kTwoPi * (1.0 + static_cast<double>(k)) * t / duration);
            pad += std::sin(kTwoPi * freq * t) * lfo;
        }
        pad *= 0.055;

        double chime = 0.0;
        for (std::size_t c = 0; c < 6; ++c) {
            const double start = static_cast<double>(c) * 2.0;
            double localT = t - start;
            if (localT < 0.0) localT += duration;
            if (localT < 2.2) {
                const double f = std::round(chimeFreqs[c] * duration) / duration;
                const double env = std::min(1.0, localT / 0.02) * std::exp(-localT * 2.4);
                chime += std::sin(kTwoPi * f * t) * env * 0.08;
            }
        }
        pcm[i] = std::clamp(static_cast<float>(pad + chime), -0.8f, 0.8f);
    }
    return pcm;
}

std::string findExistingAudioFile(std::initializer_list<const char*> candidates) {
    for (const char* path : candidates) {
        if (std::filesystem::exists(path)) {
            return path;
        }
    }
    return {};
}
} // namespace

struct Audio::Impl {
    static constexpr std::size_t kVoiceCount = 24;

    struct Voice {
        ma_sound sound{};
        ma_audio_buffer buffer{};
        bool hasSound = false;
        bool hasBuffer = false;

        void release() {
            if (hasSound) {
                ma_sound_stop(&sound);
                ma_sound_uninit(&sound);
                hasSound = false;
            }
            if (hasBuffer) {
                ma_audio_buffer_uninit(&buffer);
                hasBuffer = false;
            }
        }
    };

    ma_engine engine{};
    bool ready = false;
    AudioSettings settings{};
    bool paused = false;

    std::vector<float> launchPcm;
    std::vector<float> explosionPcm;
    std::vector<float> secondaryPcm;
    std::vector<float> bgmPcm;

    std::string launchFile;
    std::string explosionFile;
    std::string bgmFile;

    std::array<Voice, kVoiceCount> voices{};
    std::size_t nextVoice = 0;

    ma_sound bgmSound{};
    ma_audio_buffer bgmBuffer{};
    bool hasBgmSound = false;
    bool hasBgmBuffer = false;
    std::size_t acceptedCount = 0;

    void initEngine() {
        ma_engine_config cfg = ma_engine_config_init();
        if (ma_engine_init(&cfg, &engine) != MA_SUCCESS) {
            ready = false;
            return;
        }
        ready = true;

        launchPcm = generateLaunchPcm();
        explosionPcm = generateExplosionPcm(false);
        secondaryPcm = generateExplosionPcm(true);
        bgmPcm = generateAmbientBgmPcm();

        launchFile = findExistingAudioFile({"assets/audio/launch.wav", "assets/audio/launch.mp3", "assets/audio/launch.ogg"});
        explosionFile = findExistingAudioFile({"assets/audio/explosion.wav", "assets/audio/explosion.mp3", "assets/audio/explosion.ogg"});
        bgmFile = findExistingAudioFile({"assets/audio/bgm.wav", "assets/audio/bgm.mp3", "assets/audio/bgm.ogg"});

        initBgm();
    }

    void initBgm() {
        if (!ready) return;
        releaseBgm();

        if (!bgmFile.empty()) {
            if (ma_sound_init_from_file(&engine, bgmFile.c_str(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, &bgmSound) == MA_SUCCESS) {
                hasBgmSound = true;
            }
        }
        if (!hasBgmSound && !bgmPcm.empty()) {
            ma_audio_buffer_config cfg = ma_audio_buffer_config_init(
                ma_format_f32, 1, bgmPcm.size(), bgmPcm.data(), nullptr);
            cfg.sampleRate = kSampleRate;
            if (ma_audio_buffer_init(&cfg, &bgmBuffer) == MA_SUCCESS) {
                hasBgmBuffer = true;
                if (ma_sound_init_from_data_source(&engine, &bgmBuffer, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &bgmSound) == MA_SUCCESS) {
                    hasBgmSound = true;
                }
            }
        }
        if (hasBgmSound) {
            ma_sound_set_looping(&bgmSound, MA_TRUE);
            ma_sound_set_volume(&bgmSound, 0.35f);
        }
    }

    void releaseBgm() {
        if (hasBgmSound) {
            ma_sound_stop(&bgmSound);
            ma_sound_uninit(&bgmSound);
            hasBgmSound = false;
        }
        if (hasBgmBuffer) {
            ma_audio_buffer_uninit(&bgmBuffer);
            hasBgmBuffer = false;
        }
    }

    void shutdown() {
        for (auto& v : voices) {
            v.release();
        }
        releaseBgm();
        if (ready) {
            ma_engine_uninit(&engine);
            ready = false;
        }
    }

    Voice* acquireVoice() {
        for (std::size_t offset = 0; offset < kVoiceCount; ++offset) {
            const std::size_t idx = (nextVoice + offset) % kVoiceCount;
            if (!voices[idx].hasSound || !ma_sound_is_playing(&voices[idx].sound)) {
                nextVoice = (idx + 1) % kVoiceCount;
                voices[idx].release();
                return &voices[idx];
            }
        }
        Voice* recycled = &voices[nextVoice];
        nextVoice = (nextVoice + 1) % kVoiceCount;
        recycled->release();
        return recycled;
    }

    void playEffect(const std::string& filePath, const std::vector<float>& fallbackPcm,
                    const glm::vec3& position, float gain, float pitch) {
        if (!settings.sound || settings.muted || paused) return;
        ++acceptedCount;
        if (!ready) return;

        Voice* voice = acquireVoice();
        bool loaded = false;

        if (!filePath.empty()) {
            if (ma_sound_init_from_file(&engine, filePath.c_str(), MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, nullptr, &voice->sound) == MA_SUCCESS) {
                voice->hasSound = true;
                loaded = true;
            }
        }
        if (!loaded && !fallbackPcm.empty()) {
            ma_audio_buffer_config cfg = ma_audio_buffer_config_init(
                ma_format_f32, 1, fallbackPcm.size(), fallbackPcm.data(), nullptr);
            cfg.sampleRate = kSampleRate;
            if (ma_audio_buffer_init(&cfg, &voice->buffer) == MA_SUCCESS) {
                voice->hasBuffer = true;
                if (ma_sound_init_from_data_source(&engine, &voice->buffer, MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &voice->sound) == MA_SUCCESS) {
                    voice->hasSound = true;
                    loaded = true;
                }
            }
        }
        if (!loaded) {
            voice->release();
            return;
        }

        const float dist = glm::length(position);
        const float distGain = 1.0f / (1.0f + 0.008f * dist);
        const float pan = std::clamp(position.x / 45.0f, -0.8f, 0.8f);

        ma_sound_set_pan(&voice->sound, pan);
        ma_sound_set_pitch(&voice->sound, std::clamp(pitch, 0.65f, 1.5f));
        ma_sound_set_volume(&voice->sound, std::clamp(gain * distGain, 0.05f, 1.0f));
        ma_sound_start(&voice->sound);
    }
};

Audio::Audio() : impl_(std::make_unique<Impl>()) {
    impl_->initEngine();
}

Audio::~Audio() {
    if (impl_) {
        impl_->shutdown();
    }
}

void Audio::configure(AudioSettings settings, bool paused) {
    impl_->settings = settings;
    impl_->paused = paused;
    if (!impl_->ready) return;

    const float master = settings.muted ? 0.0f : std::clamp(settings.volume, 0.0f, 1.0f);
    ma_engine_set_volume(&impl_->engine, master);

    if (paused || settings.muted || !settings.sound) {
        for (auto& v : impl_->voices) {
            if (v.hasSound && ma_sound_is_playing(&v.sound)) {
                ma_sound_stop(&v.sound);
            }
        }
    }

    if (impl_->hasBgmSound) {
        const bool shouldPlayBgm = settings.music && !settings.muted && !paused;
        if (shouldPlayBgm) {
            if (!ma_sound_is_playing(&impl_->bgmSound)) {
                ma_sound_start(&impl_->bgmSound);
            }
        } else {
            if (ma_sound_is_playing(&impl_->bgmSound)) {
                ma_sound_stop(&impl_->bgmSound);
            }
            if (!settings.music) {
                ma_sound_seek_to_pcm_frame(&impl_->bgmSound, 0);
            }
        }
    }
}

void Audio::onLaunch(const LaunchEvent& event) {
    if (!(event.intensity > 0.0f)) return;
    const float typePitch = 0.94f + 0.03f * static_cast<float>(static_cast<int>(event.type));
    const float gain = std::clamp(0.45f + 0.25f * event.intensity, 0.25f, 0.9f);
    impl_->playEffect(impl_->launchFile, impl_->launchPcm, event.position, gain, typePitch);
}

void Audio::onExplosion(const ExplosionEvent& event) {
    if (!(event.intensity > 0.0f)) return;
    const auto& fallback = event.secondary ? impl_->secondaryPcm : impl_->explosionPcm;
    const float basePitch = event.secondary ? 1.18f : 0.92f;
    const float typeOffset = 0.04f * static_cast<float>(static_cast<int>(event.type));
    const float baseGain = event.secondary ? 0.55f : 0.85f;
    const float gain = std::clamp(baseGain * std::max(0.35f, event.intensity), 0.2f, 1.0f);
    impl_->playEffect(impl_->explosionFile, fallback, event.position, gain, basePitch + typeOffset);
}

void Audio::reset() {
    impl_->acceptedCount = 0;
    if (!impl_->ready) return;
    for (auto& v : impl_->voices) {
        v.release();
    }
    if (impl_->hasBgmSound) {
        ma_sound_stop(&impl_->bgmSound);
        ma_sound_seek_to_pcm_frame(&impl_->bgmSound, 0);
    }
}

std::size_t Audio::acceptedCount() const {
    return impl_->acceptedCount;
}
} // namespace fw
