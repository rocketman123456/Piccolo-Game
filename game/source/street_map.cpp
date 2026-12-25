#include "street_map.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace Narusaka
{
    using namespace Piccolo;

    void StreetMap::load(const Level& level, const std::string& url)
    {
        Json data;
        if (!g_runtime_global_context.m_asset_manager->loadJson(url, data))
            return;
        constexpr std::array<std::string_view,11> kinds {
            "street","ridge","quay","ramp","home","shop","blossom","stall","shrine","tower","square"};
        for (const auto& row : data["areas"].array_items())
        {
            const auto it = std::find(kinds.begin(), kinds.end(), row[0].string_value());
            if (it == kinds.end() || row.array_items().size() != 5)
                continue;
            const MapBounds box {{float(row[1].number_value()), float(row[2].number_value())},
                                 {float(row[3].number_value()), float(row[4].number_value())}};
            if (box.max.x <= box.min.x || box.max.y <= box.min.y)
                continue;
            if (m_areas.empty())
                m_bounds = box;
            for (int i = 0; i < 2; ++i)
            {
                m_bounds.min[i] = std::min(m_bounds.min[i], box.min[i]);
                m_bounds.max[i] = std::max(m_bounds.max[i], box.max[i]);
            }
            m_areas.push_back({box, Kind(it-kinds.begin())});
            m_coastal |= m_areas.back().kind == Kind::Quay;
        }
        m_bounds.min -= 9.f;
        m_bounds.max += 9.f;
        for (const auto& row : data["labels"].array_items())
            m_labels.push_back({{float(row[0].number_value()),float(row[1].number_value())}, row[2].string_value()});
        const auto& triggers = level.interactions();
        for (size_t i = 0; i < triggers.size(); ++i)
        {
            const auto& t = triggers.config(i);
            if (t.m_offset.squaredLength() > 0.f)
            {
                const Vector2 door(t.m_center.x,t.m_center.y);
                for (auto& area : m_areas)
                {
                    if (area.kind != Kind::Shop) continue;
                    const auto& b = area.bounds;
                    if (door.x >= b.min.x-.3f && door.x <= b.max.x+.3f &&
                        door.y >= b.min.y-.3f && door.y <= b.max.y+.3f)
                        area.entrance = door;
                }
            }
            if (!t.m_id.empty())
                m_triggers.push_back({{t.m_center.x,t.m_center.y},t.m_id});
        }
    }

    void StreetMap::track(Vector3 hero, Vector3 facing, const std::string& trigger, bool night)
    {
        m_night = night;
        m_player = {hero.x, hero.y};
        m_direction = {facing.x, facing.y};
        m_goal.reset();
        if (!trigger.empty())
            for (const auto& marker : m_triggers)
                if (marker.text == trigger)
                    m_goal = marker.position;
        // Use the footprint, not jump height. A player in a shop is not on a ramp.
        m_zone = "商店街";
        for (const auto& area : m_areas)
        {
            if (!area.bounds.contains(m_player)) continue;
            switch (area.kind)
            {
                case Kind::Square: m_zone = "周末集市"; break;
                case Kind::Ridge: m_zone = "山上步道"; break;
                case Kind::Quay: m_zone = "海边栈道"; break;
                case Kind::Ramp: m_zone = hero.y > 0 ? "北坡" : "南坡"; break;
                case Kind::Home: m_zone = "住宅"; break;
                case Kind::Shop: m_zone = "店内"; break;
                default: break;
            }
        }
    }

    void StreetMap::draw(GameCanvas& draw, float x, float y, float width, float height, float taskWidth,
                         const std::vector<Vector3>& positions) const
    {
        if (m_areas.empty() || positions.empty() || width < 320 || height < 260)
            return;
        const float compact = std::clamp(width*.215f, 156.f, 268.f);
        const float top = y + (m_overview || width-compact-24 < taskWidth ? 92.f : 48.f);
        const float room = y + height - top - (m_overview && height>=400 ? 133.f : 78.f);
        const float size = m_overview ? std::min({width-44, room*1.42f, 742.f}) : std::min(compact, room*1.42f);
        if (size < 142.f) return;
        const float mapHeight = size / 1.42f;
        const float left = x + (m_overview ? (width-size)*.5f : width-size-24);
        const float right = left+size, bottom = top+mapHeight;
        const MinimapView view(m_bounds, {{left,top},{right,bottom}}, m_player, m_overview ? 1.f : 2.15f);
        const UIColor ink = rgba(15,30,43,255), paper = rgba(250,245,223,255);
        const UIColor gold = rgba(255,190,54,255), mint = rgba(85,247,210,255);
        const UIColor water = m_night ? rgba(28,62,90,255) : rgba(58,132,152,255);
        const UIColor land = m_night ? rgba(36,68,70,255) : rgba(78,122,99,255);
        const UIColor road = m_night ? rgba(160,169,178,255) : rgba(232,221,190,255);
        const UIColor shop = m_night ? rgba(210,140,88,255) : rgba(194,100,75,255);
        const UIColor border = rgba(18,43,50,194);
        const float font = m_overview && size>480 ? 16.f : 13.f;
        const auto text = [&](float a, float b, UIColor color, const char* value) {
            draw.text({std::round(a),std::round(b)}, color, value, 0, font);
        };
        draw.fill({left-6,top-30}, {right+6,bottom+6}, ink, 7);
        draw.fill({left,top-21}, {left+4,top-9}, mint);
        text(left+10,top-22,paper,m_overview ? "街区地图" : m_zone);
        if (m_overview && size>352)
        {
            draw.triangle({left+92,top-21},{left+97,top-10},{left+87,top-10},mint);
            text(left+102,top-22,mint,"自己");
            draw.circle({left+159,top-15},3.2f,paper);
            text(left+168,top-22,paper,"居民");
            if (m_goal)
            {
                const float cx=left+220, cy=top-15;
                draw.quad({cx,cy-5},{cx+5,cy},{cx,cy+5},{cx-5,cy},gold);
                text(cx+10,top-22,gold,"目标");
            }
        }
        text(right-48,top-22,mint,m_overview ? "M  收起" : "M  全图");
        draw.fill({left,top},{right,bottom},land);
        MinimapCanvas canvas(draw,view);
        if (m_coastal)
        {
            canvas.area({{m_bounds.min.x,m_bounds.min.y},{m_bounds.max.x,-26}},water);
            canvas.area({{101,-26},{m_bounds.max.x,m_bounds.max.y}},water);
        }
        // Roads, sloped connections, roofs and landmarks come from the same bake as collision.
        for (const auto& area : m_areas)
        {
            const auto& b = area.bounds;
            const Vector2 center = (b.min+b.max)*.5f;
            switch (area.kind)
            {
                case Kind::Street:
                    canvas.area(b,road);
                    for (float a=b.min.x+1; a<b.max.x-2; a+=5)
                        canvas.area({{a,-.15f},{a+2,.15f}},paper);
                    break;
                case Kind::Square: canvas.area(b,road); break;
                case Kind::Ridge: canvas.area(b,rgba(185,202,138,255)); break;
                case Kind::Quay: canvas.area(b,rgba(207,166,111,255)); break;
                case Kind::Ramp:
                    canvas.area(b,road);
                    for (float a=b.min.y+2; a<b.max.y-1; a+=2)
                        canvas.area({{b.min.x+.55f,a},{b.max.x-.55f,a+.32f}},rgba(107,111,98,220));
                    break;
                case Kind::Shop:
                case Kind::Home:
                    canvas.area(b,area.kind==Kind::Shop ? shop : rgba(94,112,136,255),border);
                    canvas.area({{b.min.x+.5f,center.y},{b.max.x-.5f,center.y+.36f}},rgba(255,237,197,140));
                    {
                        if (area.entrance)
                        {
                            const auto& door = *area.entrance;
                            const Vector2 half = std::abs(door.x-center.x) > std::abs(door.y-center.y) ?
                                                 Vector2(.51f,1) : Vector2(1,.51f);
                            canvas.area({door-half,door+half},paper);
                        }
                        else
                        {
                            const float door = center.y>0 ? b.min.y : b.max.y;
                            canvas.area({{center.x-1,door-.51f},{center.x+1,door+.51f}},paper);
                        }
                    }
                    break;
                case Kind::Blossom: canvas.dot(center,view.scale()*1.17f,rgba(248,177,176,255),border); break;
                case Kind::Stall: canvas.area(b,shop,border); break;
                case Kind::Shrine: canvas.area(b,rgba(192,64,42,255),ink); break;
                case Kind::Tower: canvas.dot(center,view.scale()*1.42f,paper,shop); break;
            }
        }
        const auto goal = m_goal ? view.edge(m_player,*m_goal,9) : Vector2{};
        for (const auto& label : m_labels)
        {
            if (view.scale()<2.4f) break;
            if (view.scale()<3.6f && std::abs(label.position.y)<20) continue;
            const auto p = view.project(label.position);
            const float w = draw.measure(label.text, 0, font).x;
            if (p.x-w*.5f<left+3 || p.x+w*.5f>right-3 || p.y<top+font*.5f+2 || p.y>bottom-font*.5f-2)
                continue;
            if (m_goal && std::abs(p.x-goal.x)<w*.5f+10 && std::abs(p.y-goal.y)<font*.5f+10) continue;
            draw.fill({p.x-w*.5f-3,p.y-font*.5f-2},{p.x+w*.5f+3,p.y+font*.5f+2},border,2);
            text(p.x-w*.5f,p.y-font*.5f,paper,label.text.c_str());
        }
        // positions[0] is the player. Keep the goal readable when it overlaps the arrow.
        const float radius = std::clamp(view.scale()*.48f,1.5f,3.1f);
        for (size_t i=1; i<positions.size(); ++i)
            canvas.dot({positions[i].x,positions[i].y},radius,paper,ink);
        if (m_goal)
        {
            const float distance = (*m_goal-m_player).length()*view.scale();
            if (distance < 12 && view.visible(view.project(*m_goal),10))
            {
                const auto p = view.project(*m_goal);
                draw.circle(p,10,ink,4.f);
                draw.circle(p,10,gold,2.f);
            }
            else canvas.beacon(m_player,*m_goal,6,gold,ink);
        }
        canvas.arrow(m_player,m_direction,7.5f,mint,ink);
        text(right-17,top+5,paper,"N");
        draw.triangle({right-26,top+5},{right-22,top+16},{right-30,top+16},paper);
    }
} // namespace Narusaka
