#include "runtime/function/framework/component/audio/audio_source_component.h"
#include "_generated/serializer/all_serializer.h"

#include "runtime/engine.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/global/global_context.h"

#include <algorithm>
#include <cmath>

namespace Piccolo
{
    AudioSourceComponent::~AudioSourceComponent() { stop(); }

    bool AudioSourceComponent::validateResource() const
    {
        return Serializer::validFields(*this);
    }

    std::optional<Vector3> AudioSourceComponent::sourcePosition() const
    {
        if (!m_spatial)
            return std::nullopt;
        const auto object = m_parent_object.lock();
        const auto* pose  = object ? object->tryGetComponent(TransformComponent) : nullptr;
        if (pose)
            return pose->getPosition();
        return std::nullopt;
    }

    bool AudioSourceComponent::play() { return playClip(m_clip); }

    bool AudioSourceComponent::playClip(const std::string& clip)
    {
        if (!m_enabled || g_is_editor_mode)
            return false;
        stop();
        const auto& audio    = g_runtime_global_context.m_audio_system;
        const auto  position = sourcePosition();
        if (!audio || clip.empty() || (m_spatial && !position))
            return false;

        m_sound = audio->play(clip, m_loop, m_play_volume.value_or(m_volume), position, m_pitch);
        m_audio = audio;
        return m_sound != 0;
    }

    void AudioSourceComponent::stop()
    {
        if (auto audio = m_audio.lock(); audio && m_sound)
            audio->stop(m_sound);
        m_sound = 0;
        m_audio.reset();
        // Level calls stop on leaving play. Manual stops during play must stay silent.
        m_start_pending = g_is_editor_mode;
        if (g_is_editor_mode)
            m_play_volume.reset();
    }

    bool AudioSourceComponent::isPlaying() const
    {
        const auto audio = m_audio.lock();
        return audio && m_sound && audio->isPlaying(m_sound);
    }

    void AudioSourceComponent::setVolume(float volume)
    {
        if (!std::isfinite(volume))
            return;
        volume = std::clamp(volume, 0.f, 1.f);
        if (g_is_editor_mode)
            m_volume = volume;
        else
            m_play_volume = volume;
        if (auto audio = m_audio.lock(); audio && m_sound)
            audio->setVolume(m_sound, volume);
    }

    void AudioSourceComponent::setEnabled(bool enabled)
    {
        if (m_enabled == enabled)
            return;
        m_enabled = enabled;
        if (!enabled)
            stop();
        else
            m_start_pending = true;
    }

    void AudioSourceComponent::tick(float)
    {
        if (!m_enabled || g_is_editor_mode)
            return;
        if (m_start_pending)
        {
            // Attempt once per activation, including for an unavailable audio device or clip.
            m_start_pending = false;
            if (m_play_on_start)
                play();
            return;
        }
        if (!m_sound)
            return;

        const auto audio = m_audio.lock();
        if (!audio || !audio->isPlaying(m_sound))
            stop();
        else if (m_spatial && m_follow)
        {
            if (auto position = sourcePosition())
                audio->setPosition(m_sound, *position);
            else
                stop();
        }
    }
} // namespace Piccolo
