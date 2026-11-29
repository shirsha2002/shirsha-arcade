#pragma once

#include <SFML/Audio.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace arcade {

// Original, generated effects: no sound files or working-directory dependencies.
// The game keeps running silently if the machine has no usable audio device.
class Audio {
public:
    Audio() noexcept {
        try {
            if (sf::PlaybackDevice::getAvailableDevices().empty()) return;
            for (std::size_t i = 0; i < effectCount; ++i) {
                const auto samples = synthesize(i);
                if (!buffers_[i].loadFromSamples(samples.data(), samples.size(), 1,
                                                sampleRate, {sf::SoundChannel::Mono}))
                    return;
            }
            // SFML opens the playback device when its first Sound is created.
            // SoundBuffer alone contains PCM and does not keep a device alive.
            voices_[0] = std::make_unique<sf::Sound>(buffers_[0]);
            if (!sf::PlaybackDevice::getDevice()) return;
            for (std::size_t i = 0; i < voices_.size(); ++i) {
                if (i != 0) voices_[i] = std::make_unique<sf::Sound>(buffers_[0]);
                voices_[i]->setSpatializationEnabled(false);
            }
            available_ = enabled_ = true;
        } catch (...) {
            available_ = enabled_ = false;
        }
    }

    // sf::Sound holds a buffer reference, so this manager deliberately stays put.
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;
    Audio(Audio&&) = delete;
    Audio& operator=(Audio&&) = delete;

    void setEnabled(bool enabled) noexcept {
        enabled_ = enabled && available_;
        if (!enabled_) stopAll();
    }

    [[nodiscard]] bool enabled() const noexcept { return enabled_; }

    void play(const std::string& id) noexcept {
        if (!enabled_) return;
        const auto found = std::find(ids.begin(), ids.end(), std::string_view(id));
        if (found == ids.end()) return;
        const std::size_t effect = static_cast<std::size_t>(found - ids.begin());
        const auto now = Clock::now();
        if (lastPlayed_[effect] != Clock::time_point{} &&
            now - lastPlayed_[effect] < std::chrono::milliseconds(retriggerMs[effect]))
            return;
        try {
            if (effect == 0 || effect == 7 || effect == 8) stopAll();
            std::size_t chosen = nextVoice_;
            for (std::size_t i = 0; i < voices_.size(); ++i) {
                const std::size_t candidate = (nextVoice_ + i) % voices_.size();
                if (voices_[candidate]->getStatus() != sf::SoundSource::Status::Playing) {
                    chosen = candidate;
                    break;
                }
            }
            auto& sound = *voices_[chosen];
            sound.stop();
            sound.setBuffer(buffers_[effect]);
            sound.setVolume(volumes[effect]);
            sound.setPitch(1.f);
            sound.play();
            // Playback failures are isolated from simulation and rendering.
            if (!sf::PlaybackDevice::getDevice()) {
                available_ = false;
                setEnabled(false);
                return;
            }
            nextVoice_ = (chosen + 1) % voices_.size();
            lastPlayed_[effect] = now;
        } catch (...) {
            available_ = false;
            setEnabled(false);
        }
    }

private:
    using Clock = std::chrono::steady_clock;
    static constexpr unsigned sampleRate = 44100;
    static constexpr std::size_t effectCount = 11;
    static constexpr double tau = 6.2831853071795864769;
    inline static constexpr std::array<std::string_view, effectCount> ids = {
        "start", "shoot", "bomb", "explode", "hit", "pickup", "kill", "win", "lose", "click", "shield"
    };
    inline static constexpr std::array<float, effectCount> volumes = {
        35.f, 26.f, 25.f, 42.f, 30.f, 33.f, 28.f, 38.f, 32.f, 18.f, 28.f
    };
    inline static constexpr std::array<int, effectCount> retriggerMs = {
        160, 55, 70, 70, 110, 80, 70, 300, 300, 45, 100
    };

    // Members are ordered so every voice dies before the buffers it references.
    std::array<sf::SoundBuffer, effectCount> buffers_;
    std::array<std::unique_ptr<sf::Sound>, 16> voices_;
    std::array<Clock::time_point, effectCount> lastPlayed_{};
    std::size_t nextVoice_ = 0;
    bool available_ = false;
    bool enabled_ = false;

    void stopAll() noexcept {
        for (auto& voice : voices_) {
            if (!voice) continue;
            try { voice->stop(); } catch (...) {}
        }
    }

    // Smooth attack/release removes clicks; a soft upper harmonic adds body.
    static void tone(std::vector<double>& mix, double start, double duration,
                     double fromHz, double toHz, double gain, double harmonic = .14) {
        const auto begin = static_cast<std::size_t>(start * sampleRate);
        const auto count = static_cast<std::size_t>(duration * sampleRate);
        double phase = 0;
        for (std::size_t i = 0; i < count && begin + i < mix.size(); ++i) {
            const double t = static_cast<double>(i) / sampleRate;
            const double u = t / duration;
            const double frequency = fromHz + (toHz - fromHz) * u;
            phase += tau * frequency / sampleRate;
            const double attack = std::min(1.0, t / .004);
            const double release = std::clamp((duration - t) / .020, 0.0, 1.0);
            const double envelope = attack * release * std::exp(-3.4 * u);
            mix[begin + i] += gain * envelope *
                (std::sin(phase) + harmonic * std::sin(phase * 2.0));
        }
    }

    static void noise(std::vector<double>& mix, double duration, double gain, double smoothing) {
        std::uint32_t seed = 0x7d32b41u;
        double filtered = 0;
        const auto count = std::min(mix.size(), static_cast<std::size_t>(duration * sampleRate));
        for (std::size_t i = 0; i < count; ++i) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            const double white = (static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0;
            filtered += smoothing * (white - filtered);
            const double t = static_cast<double>(i) / sampleRate;
            const double envelope = std::min(1.0, t / .003) * std::exp(-7.0 * t / duration) *
                std::clamp((duration - t) / .025, 0.0, 1.0);
            mix[i] += filtered * gain * envelope;
        }
    }

    static std::vector<std::int16_t> synthesize(std::size_t effect) {
        constexpr std::array<double, effectCount> durations = {
            .48, .14, .20, .58, .25, .36, .29, .96, .78, .07, .36
        };
        std::vector<double> mix(static_cast<std::size_t>(durations[effect] * sampleRate));
        switch (effect) {
        case 0: // Confident three-note launch cue.
            tone(mix, .00, .18, 392, 392, .42);
            tone(mix, .10, .18, 523.25, 523.25, .42);
            tone(mix, .20, .28, 783.99, 783.99, .48);
            break;
        case 1: // Short mechanical shot, with a downward energy sweep.
            tone(mix, 0, .12, 960, 155, .58, .07);
            tone(mix, 0, .09, 125, 65, .26, .05);
            noise(mix, .045, .50, .60);
            break;
        case 2: // Bomb placement has a low thud and tiny arming ping.
            tone(mix, 0, .15, 145, 72, .62, .08);
            tone(mix, .035, .10, 1220, 1220, .22, .02);
            break;
        case 3:
            noise(mix, .55, 1.8, .13);
            tone(mix, 0, .52, 98, 32, .62, .06);
            tone(mix, 0, .16, 220, 58, .18, .04);
            break;
        case 4:
            tone(mix, 0, .20, 240, 85, .55, .28);
            noise(mix, .10, .48, .40);
            break;
        case 5: // Clear, sparkling reward.
            tone(mix, .00, .18, 659.25, 659.25, .42, .06);
            tone(mix, .075, .18, 987.77, 987.77, .44, .06);
            tone(mix, .15, .20, 1318.51, 1318.51, .34, .06);
            break;
        case 6:
            noise(mix, .17, .70, .18);
            tone(mix, 0, .16, 210, 58, .46, .12);
            tone(mix, .07, .21, 523.25, 783.99, .26, .07);
            break;
        case 7: // Compact major-chord victory fanfare.
            tone(mix, .00, .23, 523.25, 523.25, .38);
            tone(mix, .14, .23, 659.25, 659.25, .38);
            tone(mix, .28, .23, 783.99, 783.99, .38);
            tone(mix, .44, .48, 1046.50, 1046.50, .34, .05);
            tone(mix, .44, .48, 659.25, 659.25, .23, .05);
            tone(mix, .44, .48, 783.99, 783.99, .23, .05);
            break;
        case 8:
            tone(mix, .00, .28, 392, 392, .42, .08);
            tone(mix, .18, .28, 329.63, 329.63, .42, .08);
            tone(mix, .36, .40, 261.63, 196, .43, .08);
            break;
        case 9:
            tone(mix, 0, .065, 880, 620, .40, .03);
            break;
        case 10:
            tone(mix, 0, .32, 440, 880, .34, .07);
            tone(mix, .04, .28, 659.25, 1318.5, .22, .04);
            break;
        }
        std::vector<std::int16_t> pcm;
        pcm.reserve(mix.size());
        for (const double sample : mix)
            pcm.push_back(static_cast<std::int16_t>(std::tanh(sample) * 28000.0));
        return pcm;
    }
};

} // namespace arcade
