#pragma once

#include "runtime/core/meta/json.h"
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Piccolo
{
    class GObject;
    class Level;
    class StoryRuntime;
    class StoryTimeline;
    class AudioSystem;

    // Binds authored names once per level. Apply after simulation, before camera submission.
    class StoryStage
    {
    public:
        ~StoryStage();
        bool bind(const Level& level, const Json& definition, std::string& error);
        void apply(const Level& level, StoryRuntime& story);
        void camera(const StoryTimeline& timeline) const;
        void reset();
    private:
        struct Actor
        {
            std::weak_ptr<GObject> object;
            bool directed {};
        };
        std::map<std::string, Actor> m_cast;
        std::weak_ptr<AudioSystem> m_audio;
        std::vector<std::uint64_t> m_voices;
    };
}
