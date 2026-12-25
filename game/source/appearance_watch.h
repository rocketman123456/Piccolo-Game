#pragma once
#include "runtime/core/meta/json.h"
#include <filesystem>
#include <map>
#include <memory>
#include <vector>

namespace Piccolo { class GObject; class Level; }
namespace Narusaka
{
    class AppearanceWatch
    {
    public:
        void bind(const Piccolo::Level& level);
        void update(const Piccolo::Level& level, const Json& profiles, float dt);
    private:
        struct Actor
        {
            std::weak_ptr<Piccolo::GObject> object;
            std::string original, current;
        };
        using Stamp = std::pair<std::filesystem::file_time_type,std::filesystem::file_time_type>;
        std::vector<Actor> m_actors;
        std::map<std::string,Stamp> m_stamps;
        size_t m_population {};
        float m_delay {};
    };
}
