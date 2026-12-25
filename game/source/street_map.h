#pragma once
#include "runtime/function/ui/minimap.h"
#include "runtime/core/math/vector3.h"
#include <optional>
#include <string>
#include <vector>

namespace Piccolo { class Level; }

namespace Narusaka
{
    class StreetMap
    {
    public:
        void load(const Piccolo::Level& level, const std::string& url);
        void track(Piccolo::Vector3 hero, Piccolo::Vector3 facing, const std::string& trigger, bool night);
        void target(Piccolo::Vector3 p) { m_goal = Piccolo::Vector2(p.x, p.y); }
        void toggle() { m_overview = !m_overview; }
        bool overview() const { return m_overview; }
        void draw(Piccolo::GameCanvas& draw, float x, float y, float width, float height, float taskWidth,
                  const std::vector<Piccolo::Vector3>& positions) const;

    private:
        enum class Kind { Street, Ridge, Quay, Ramp, Home, Shop, Blossom, Stall, Shrine, Tower, Square };
        struct Area { Piccolo::MapBounds bounds; Kind kind; std::optional<Piccolo::Vector2> entrance {}; };
        struct Label { Piccolo::Vector2 position; std::string text; };
        std::vector<Area> m_areas;
        std::vector<Label> m_labels, m_triggers;
        Piccolo::MapBounds m_bounds {};
        Piccolo::Vector2 m_player, m_direction;
        std::optional<Piccolo::Vector2> m_goal;
        const char* m_zone {"商店街"};
        bool m_night {}, m_overview {}, m_coastal {};
    };
}
