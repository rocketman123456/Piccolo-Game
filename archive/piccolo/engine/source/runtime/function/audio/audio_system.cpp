#include "runtime/function/audio/audio_system.h"

#include "runtime/core/base/macro.h"
#include "runtime/resource/config_manager/config_manager.h"
#include "runtime/resource/asset_manager/asset_manager.h"

#include <miniaudio.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <unordered_map>

namespace Piccolo
{
    namespace
    {
        float gain(float value) { return std::isfinite(value) ? std::clamp(value, 0.f, 1.f) : 0.f; }

        struct Voice
        {
            ma_sound sound;
            bool initialized {false};
            std::optional<Vector3> position;

            Voice() = default;
            Voice(const Voice&) = delete;
            Voice& operator=(const Voice&) = delete;
            ~Voice()
            {
                if (initialized)
                    ma_sound_uninit(&sound);
            }
        };
    } // namespace

    struct AudioSystem::Impl
    {
        explicit Impl(Output mode) : output(mode) {}

        Output output;
        bool failed {false};
        std::unique_ptr<ma_engine> engine;
        SoundID next_id {1};
        // Node-based storage keeps every ma_sound address stable while mixing.
        std::unordered_map<SoundID, Voice> voices;
        Vector3 listener, forward {0, 1, 0}, right {1, 0, 0}, up {0, 0, 1};

        bool open()
        {
            if (engine || failed)
                return engine != nullptr;

            auto config = ma_engine_config_init();
            if (output == Output::Offline)
            {
                config.noDevice = MA_TRUE;
                config.channels = 2;
                config.sampleRate = 48000;
            }
            auto mixer = std::make_unique<ma_engine>();
            const ma_result result = ma_engine_init(&config, mixer.get());
            if (result != MA_SUCCESS)
            {
                // Do not retry a missing device every frame. clear() allows a fresh attempt.
                failed = true;
                if (g_runtime_global_context.m_logger_system)
                    LOG_WARN("Audio output unavailable ({})", ma_result_description(result));
                return false;
            }
            // Stereo panning alone cannot distinguish front from back.
            constexpr float pi = 3.14159265f;
            ma_engine_listener_set_cone(mixer.get(), 0, pi, 2.f * pi, .68f);
            engine = std::move(mixer);
            return true;
        }

        void updatePosition(Voice& voice) const
        {
            // Convert Z-up world coordinates to miniaudio listener space (+Y up, -Z forward).
            // Only the atomic sound position changes while the device thread is rendering.
            const auto delta = *voice.position - listener;
            ma_sound_set_position(&voice.sound, delta.dotProduct(right), delta.dotProduct(up), -delta.dotProduct(forward));
        }
    };

    AudioSystem::AudioSystem(Output output) : m_impl(std::make_unique<Impl>(output)) {}
    AudioSystem::~AudioSystem() { clear(); }

    AudioSystem::SoundID AudioSystem::play(const std::string& asset_url, bool loop, float volume,
                                           std::optional<Vector3> position, float pitch)
    {
        if (asset_url.empty() || asset_url.find('\0') != std::string::npos ||
            !(pitch > 0.f) || !std::isfinite(pitch) || (position && !std::isfinite(position->squaredLength())))
            return 0;
        std::filesystem::path path;
        try
        {
            if (asset_url.compare(0, 8, "asset://") == 0)
            {
                const auto& assets = g_runtime_global_context.m_asset_manager;
                if (!assets)
                    return 0;
                path = assets->getFullPath(asset_url);
            }
            else
            {
                path = std::filesystem::u8path(asset_url);
                if (const auto& config = g_runtime_global_context.m_config_manager; config && path.is_relative())
                    path = config->getRootFolder() / path;
            }
        }
        catch (const std::filesystem::filesystem_error&)
        {
            return 0;
        }
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error) || !m_impl->open())
            return 0;

        const SoundID id = m_impl->next_id++;
        auto& voice = m_impl->voices.try_emplace(id).first->second;
#ifdef _WIN32
        const auto load = ma_sound_init_from_file_w;
#else
        const auto load = ma_sound_init_from_file;
#endif
        const auto result = load(m_impl->engine.get(), path.c_str(), 0, nullptr, nullptr, &voice.sound);
        if (result != MA_SUCCESS)
        {
            m_impl->voices.erase(id);
            if (g_runtime_global_context.m_logger_system)
                LOG_WARN("Cannot decode audio {} ({})", asset_url, ma_result_description(result));
            return 0;
        }
        voice.initialized = true;
        ma_sound_set_looping(&voice.sound, loop);
        ma_sound_set_volume(&voice.sound, gain(volume));
        ma_sound_set_positioning(&voice.sound, ma_positioning_relative);
        ma_sound_set_pitch(&voice.sound, pitch);
        ma_sound_set_attenuation_model(&voice.sound, ma_attenuation_model_exponential);
        ma_sound_set_min_distance(&voice.sound, 1.5f);
        ma_sound_set_rolloff(&voice.sound, 1.6f);
        ma_sound_set_spatialization_enabled(&voice.sound, position.has_value());
        if (position)
        {
            voice.position = position;
            m_impl->updatePosition(voice);
        }
        if (ma_sound_start(&voice.sound) != MA_SUCCESS)
        {
            stop(id);
            return 0;
        }
        return id;
    }

    void AudioSystem::stop(SoundID id) { m_impl->voices.erase(id); }
    void AudioSystem::stopAll() { m_impl->voices.clear(); }

    void AudioSystem::clear()
    {
        stopAll();
        if (m_impl->engine)
            ma_engine_uninit(m_impl->engine.get());
        m_impl->engine.reset();
        m_impl->failed = false;
    }

    void AudioSystem::tick()
    {
        auto& voices = m_impl->voices;
        for (auto it = voices.begin(); it != voices.end();)
        {
            if (ma_sound_at_end(&it->second.sound))
                it = voices.erase(it);
            else
                ++it;
        }
    }

    void AudioSystem::setVolume(SoundID id, float volume)
    {
        if (auto it = m_impl->voices.find(id); it != m_impl->voices.end())
            ma_sound_set_volume(&it->second.sound, gain(volume));
    }

    void AudioSystem::setPosition(SoundID id, const Vector3& position)
    {
        auto it = m_impl->voices.find(id);
        if (it == m_impl->voices.end() || !std::isfinite(position.squaredLength()))
            return;
        auto& voice = it->second;
        voice.position = position;
        m_impl->updatePosition(voice);
        ma_sound_set_spatialization_enabled(&voice.sound, MA_TRUE);
    }

    void AudioSystem::setListener(const Vector3& position, const Vector3& forward, const Vector3& up)
    {
        const Vector3 right = forward.crossProduct(up);
        if (!std::isfinite(position.squaredLength()) || !std::isfinite(right.squaredLength()) || right.isZeroLength())
            return;
        m_impl->listener = position;
        m_impl->forward = forward.normalisedCopy();
        m_impl->right = right.normalisedCopy();
        m_impl->up = m_impl->right.crossProduct(m_impl->forward);
        for (auto& entry : m_impl->voices)
            if (entry.second.position)
                m_impl->updatePosition(entry.second);
    }

    bool AudioSystem::isPlaying(SoundID id) const
    {
        const auto it = m_impl->voices.find(id);
        return it != m_impl->voices.end() && ma_sound_is_playing(&it->second.sound) && !ma_sound_at_end(&it->second.sound);
    }

    void AudioSystem::visitActiveSources(const std::function<void(const Vector3&)>& visit) const
    {
        for (const auto& [id, voice] : m_impl->voices)
            if (voice.position && ma_sound_is_playing(&voice.sound) && !ma_sound_at_end(&voice.sound) &&
                ma_sound_get_volume(&voice.sound) > 0.f)
                visit(*voice.position);
    }

    bool AudioSystem::isInitialized() const { return m_impl->engine != nullptr; }
    std::size_t AudioSystem::soundCount() const { return m_impl->voices.size(); }

    bool AudioSystem::mix(float* interleaved_stereo, std::uint32_t frames)
    {
        if (m_impl->output != Output::Offline || !interleaved_stereo || !frames)
            return false;
        if (!m_impl->engine)
        {
            std::fill_n(interleaved_stereo, std::size_t(frames) * 2, 0.f);
            return true;
        }
        // A block may outlast the last voice. miniaudio pads the remainder with silence.
        return ma_engine_read_pcm_frames(m_impl->engine.get(), interleaved_stereo, frames, nullptr) == MA_SUCCESS;
    }
} // namespace Piccolo
