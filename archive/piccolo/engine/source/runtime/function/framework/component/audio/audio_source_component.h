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
        const char* resourceConstraint() const override { return "Volume must be between 0 and 1; pitch between 0.5 and 2"; }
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

        META(Enable, Label="Audio Clip", Category="Audio", AssetType="AudioClip")
        std::string m_clip;
        META(Enable, Label="Play On Start", Category="Audio")
        bool m_play_on_start {true};
        META(Enable, Label="Loop", Category="Audio")
        bool m_loop {false};
        META(Enable, Label="Volume", Category="Audio", Unit="linear", Widget="Slider", Min=0, Max=1, Step=0.01)
        float m_volume {1.f};
        META(Enable, Label="Spatial", Category="Audio")
        bool m_spatial {false};
        META(Enable, Label="Pitch", Category="Audio", Unit="ratio", Widget="Slider", Min=0.5, Max=2, Step=0.01)
        float m_pitch {1.f};
        META(Enable, Label="Follow", Category="Audio")
        bool m_follow {true};

        std::weak_ptr<AudioSystem> m_audio;
        AudioSystem::SoundID       m_sound {0};
        std::optional<float>       m_play_volume;
        bool                       m_enabled {true};
        bool                       m_start_pending {true};
    };
} // namespace Piccolo
