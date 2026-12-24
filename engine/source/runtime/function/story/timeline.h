#pragma once

#include "runtime/core/meta/json.h"

#include <map>
#include <string>
#include <vector>

namespace Piccolo
{
    class StoryTimeline
    {
    public:
        static std::vector<std::string> validate(const Json& definition);
        bool start(const Json& timeline, std::string& error);
        // The first tick (including tick(0)) dispatches cues at zero.
        void tick(float dt);
        void confirm();
        void skip();
        bool active() const { return m_active; }
        float time() const { return static_cast<float>(m_time); }
        float opacity() const { return m_opacity; }
        const Json& dialogue() const { return m_dialogue; }
        const std::vector<Json>& sounds() const { return m_sounds; }
        const Json& camera() const { return m_camera; }
        const Json& action(const std::string& actor) const;
        const Json& move(const std::string& actor) const;
        const Json& previousMove(const std::string& actor) const;
        Json snapshot() const;
        bool restore(const Json& timeline, const Json& saved, std::string& error);

    private:
        struct Tracks
        {
            Json move, previous, action;
        };
        void sample(double time);
        void apply(const Json& cue);

        std::vector<Json> m_cues, m_sounds;
        std::map<std::string, Tracks> m_tracks;
        std::size_t m_next {0};
        double m_time {0}, m_duration {0};
        bool m_active {false}, m_armed {false};
        Json m_dialogue, m_camera, m_cameraFrom, m_cameraCue, m_fade;
        float m_opacity {0}, m_opacityFrom {0};
    };
} // namespace Piccolo
