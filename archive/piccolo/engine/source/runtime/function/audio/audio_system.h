#pragma once

#include "runtime/core/math/vector3.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace Piccolo
{
    // Control voices on the game thread. The mixer owns its device callback.
    class AudioSystem
    {
    public:
        using SoundID = std::uint64_t;
        enum class Output { Device, Offline };

        explicit AudioSystem(Output output = Output::Device);
        ~AudioSystem();
        AudioSystem(const AudioSystem&) = delete;
        AudioSystem& operator=(const AudioSystem&) = delete;

        // Returns zero on failure. A position enables 3D attenuation in world units.
        SoundID play(const std::string& asset_url, bool loop = false, float volume = 1.f,
                     std::optional<Vector3> position = std::nullopt, float pitch = 1.f);
        void stop(SoundID id);
        void stopAll();
        void clear();
        void tick();
        void setVolume(SoundID id, float volume);
        void setPosition(SoundID id, const Vector3& position);
        void setListener(const Vector3& position, const Vector3& forward, const Vector3& up = Vector3::UNIT_Z);

        bool isPlaying(SoundID id) const;
        bool isInitialized() const;
        std::size_t soundCount() const;
        void visitActiveSources(const std::function<void(const Vector3&)>& visit) const;

        // Offline only. Write two interleaved float samples per frame at 48 kHz.
        bool mix(float* interleaved_stereo, std::uint32_t frames);

    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;
    };
} // namespace Piccolo
