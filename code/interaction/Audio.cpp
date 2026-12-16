#include "Audio.h"
#include <miniaudio.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <vector>

namespace fw {
namespace {
constexpr ma_uint32 kSampleRate = 44100;
constexpr double kTwoPi = 6.28318530717958647692;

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

std::vector<float> loadEffect(const char* path) {
    auto config = ma_decoder_config_init(ma_format_f32, 1, kSampleRate);
    ma_uint64 count = 0;
    void* data = nullptr;
    if (ma_decode_file(path, &config, &count, &data) != MA_SUCCESS || count == 0) {
        ma_free(data, &config.allocationCallbacks);
        std::cerr << "Could not load firework sound: " << path << '\n';
        return {};
    }
    const auto release = [&config](void* buffer) { ma_free(buffer, &config.allocationCallbacks); };
    const std::unique_ptr<void, decltype(release)> pcm(data, release);
    const auto* samples = static_cast<const float*>(pcm.get());
    return {samples, samples + count};
}

} // namespace

struct Audio::Impl {
    static constexpr std::size_t kVoiceCount = 24;

    struct Voice {
        ma_sound sound{};
        ma_audio_buffer buffer{};
        bool hasSound = false;
        bool hasBuffer = false;
        bool suspended = false;
        float gain = 0.f;

        void release() {
            suspended = false;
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

        launchPcm = loadEffect("assets/audio/launch.wav");
        explosionPcm = loadEffect("assets/audio/explosion.wav");
        secondaryPcm = loadEffect("assets/audio/secondary.wav");
        bgmPcm = generateAmbientBgmPcm();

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

    void rebalanceVoices() {
        float total = 0.f;
        for (const auto& voice : voices) {
            if (voice.hasSound && ma_sound_is_playing(&voice.sound)) total += voice.gain;
        }
        const float ceiling = settings.music ? .68f : .90f;
        const float mixGain = total > ceiling ? ceiling / total : 1.f;
        for (auto& voice : voices) {
            if (voice.hasSound && ma_sound_is_playing(&voice.sound)) {
                ma_sound_set_volume(&voice.sound, voice.gain * mixGain);
            }
        }
    }

    void playEffect(const std::vector<float>& pcm,
                    const glm::vec3& position, float gain, float pitch) {
        if (!settings.sound || settings.muted || paused) return;
        ++acceptedCount;
        if (!ready || pcm.empty()) return;

        Voice* voice = acquireVoice();
        auto config = ma_audio_buffer_config_init(
            ma_format_f32, 1, pcm.size(), pcm.data(), nullptr);
        config.sampleRate = kSampleRate;
        if (ma_audio_buffer_init(&config, &voice->buffer) != MA_SUCCESS) return;
        voice->hasBuffer = true;
        if (ma_sound_init_from_data_source(&engine, &voice->buffer,
                MA_SOUND_FLAG_NO_SPATIALIZATION, nullptr, &voice->sound) != MA_SUCCESS) {
            voice->release();
            return;
        }
        voice->hasSound = true;

        const float distGain = 1.f / (1.f + .006f * glm::length(position));
        const float pan = std::clamp(position.x / 60.f, -.7f, .7f);
        voice->gain = gain * distGain;
        ma_sound_set_pan(&voice->sound, pan);
        ma_sound_set_pitch(&voice->sound, pitch);
        ma_sound_set_volume(&voice->sound, 0.f);
        ma_sound_start(&voice->sound);
        rebalanceVoices();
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
    const bool musicChanged = impl_->settings.music != settings.music;
    const bool pauseChanged = impl_->paused != paused;
    impl_->settings = settings;
    impl_->paused = paused;
    if (!impl_->ready) return;

    const float master = settings.muted ? 0.0f : std::clamp(settings.volume, 0.0f, 1.0f);
    ma_engine_set_volume(&impl_->engine, master);
    if (settings.muted || !settings.sound) {
        for (auto& voice : impl_->voices) voice.release();
    } else if (pauseChanged) {
        for (auto& voice : impl_->voices) {
            if (!voice.hasSound) continue;
            if (paused && ma_sound_is_playing(&voice.sound)) {
                // Stopping the node preserves the clip's PCM cursor.
                voice.suspended = ma_sound_stop(&voice.sound) == MA_SUCCESS;
            } else if (!paused && voice.suspended) {
                voice.suspended = false;
                if (!ma_sound_at_end(&voice.sound)) {
                    ma_sound_set_volume(&voice.sound, 0.f);
                    ma_sound_start(&voice.sound);
                }
            }
        }
    }
    if (musicChanged || (pauseChanged && !paused)) impl_->rebalanceVoices();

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
    const float pitch = .98f + .012f * static_cast<float>(static_cast<int>(event.type));
    impl_->playEffect(impl_->launchPcm, event.position, .46f, pitch);
}

void Audio::onExplosion(const ExplosionEvent& event) {
    if (!(event.intensity > 0.0f)) return;
    const auto& pcm = event.secondary ? impl_->secondaryPcm : impl_->explosionPcm;
    const float typeOffset = .012f * static_cast<float>(static_cast<int>(event.type));
    const float intensity = std::clamp(event.intensity / 6.f, .65f, 1.1f);
    const float gain = (event.secondary ? .30f : .88f) * intensity;
    impl_->playEffect(pcm, event.position, gain, .97f + typeOffset);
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
