#pragma once

#include "runtime/function/audio/audio_system.h"
#include "runtime/function/framework/component/component.h"

#include <optional>
#include <string>

namespace Piccolo
{
    REFLECTION_TYPE(AudioSourceComponent)
    CLASS(AudioSourceComponent : public Component, WhiteListFields, WhiteListMethods)
    {
        REFLECTION_BODY(AudioSourceComponent)

    public:
        ~AudioSourceComponent() override;

        bool validateResource() const override;
        const char* resourceConstraint() const override { return "Volume must be between 0 and 1"; }
        void tick(float delta_time) override;

        META(Enable)
        bool play();
        META(Enable)
        void stop();

        // Play an override without changing the authored sound.
        bool playClip(const std::string& clip);
        bool isPlaying() const;
        void setEnabled(bool enabled);
        void setVolume(float volume);

    private:
        std::optional<Vector3> sourcePosition() const;

        META(Enable)
        std::string m_clip;
        META(Enable)
        bool m_play_on_start {true};
        META(Enable)
        bool m_loop {false};
        META(Enable)
        float m_volume {1.f};
        META(Enable)
        bool m_spatial {false};

        std::weak_ptr<AudioSystem> m_audio;
        AudioSystem::SoundID       m_sound {0};
        std::optional<float>       m_play_volume;
        bool                       m_enabled {true};
        bool                       m_start_pending {true};
    };
} // namespace Piccolo
