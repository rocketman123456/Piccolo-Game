#pragma once
#include "runtime/function/ui/minimap.h"
#include "runtime/function/ui/ui_document.h"
#include "runtime/function/navigation/navigation_grid.h"
#include <optional>
#include <string>
#include <vector>

namespace Piccolo { class Level; class PhysicsScene; class CharacterController; }

namespace Narusaka
{
    class RoomActor;
    class StreetMap
    {
    public:
        void load(const Piccolo::Level& level, const std::string& url);
        void track(Piccolo::Vector3 hero, Piccolo::Vector3 facing, const std::string& trigger, bool night);
        void target(Piccolo::Vector3 p) { m_goal = Piccolo::Vector2(p.x, p.y); m_radius = 2.f; }
        void toggle() { m_overview = !m_overview; }
        void navigate(Piccolo::Vector3 hero, Piccolo::PhysicsScene& scene, const Piccolo::CharacterController& walker,const RoomActor& rooms);
        void invalidate() {m_grid.reset();m_route.clear();}
        const auto& route() const { return m_route; }
        float remaining() const;
        bool arrived() const { return m_arrived; }
        bool overview() const { return m_overview; }
        void draw(float x, float y, float width, float height, float taskWidth,
                  const std::vector<Piccolo::Vector3>& positions) const;

    private:
        mutable Piccolo::UIDocument m_ui;
        void terrain(Piccolo::GameCanvas& draw, Piccolo::UIRect area, const std::vector<Piccolo::Vector3>& positions) const;
        enum class Kind { Street, Ridge, Quay, Ramp, Home, Shop, Blossom, Stall, Shrine, Tower, Square, Forest, Trail, Field };
        bool woodland() const { return !m_areas.empty() && m_areas.front().kind == Kind::Forest; }
        struct Area
        {
            Piccolo::MapBounds bounds;
            Kind kind;
            std::optional<Piccolo::Vector2> entrance {};
            int floors {1};
            float storey {};
            Piccolo::MapBounds stairs {};
        };
        struct Label { Piccolo::Vector2 position; std::string text; float radius {}; };
        std::vector<Area> m_areas;
        struct Exit { Piccolo::MapBounds bounds; Piccolo::Vector3 door, foot; };
        std::vector<Exit> m_exits;
        std::vector<Label> m_labels, m_triggers;
        Piccolo::MapBounds m_bounds {};
        Piccolo::Vector2 m_player, m_direction;
        std::optional<Piccolo::Vector2> m_goal;
        std::optional<Piccolo::NavigationGrid> m_grid;
        std::vector<Piccolo::Vector3> m_route;
        Piccolo::Vector3 m_origin, m_destination;
        float m_radius {},m_playerZ {};
        bool m_arrived {};
        const char* m_zone {"商店街"};
        int m_floor {}, m_floors {};
        bool m_night {}, m_overview {}, m_coastal {};
    };
}
