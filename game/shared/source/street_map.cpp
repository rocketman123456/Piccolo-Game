#include "game_controls.h"
#include "street_map.h"
#include "room_actor.h"
#include "runtime/function/controller/character_controller.h"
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
        m_ui.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/ui/map.ui.json"));
        constexpr std::array<std::string_view,14> kinds {
            "street","ridge","quay","ramp","home","shop","blossom","stall","shrine","tower","square","forest","trail","field"};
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
        for (const auto& building : data["buildings"].array_items())
        {
            const auto vector = [](const Json& v) { return Vector2(float(v[0].number_value()),float(v[1].number_value())); };
            const auto front = vector(building["front"]), right = vector(building["right"]), inward = vector(building["inward"]);
            const auto center = front + inward * float(building["depth"].number_value()*.5);
            for (auto& area : m_areas)
            {
                if ((area.kind!=Kind::Home && area.kind!=Kind::Shop) || !area.bounds.contains(center)) continue;
                area.floors = building["floors"].int_value();
                area.storey = float(building["storey"].number_value());
                const auto axis = front + right*float(building["stair_x"].number_value());
                const auto a = axis + inward*float(building["stair_start"].number_value()) - right;
                const auto b = axis + inward*float(building["stair_end"].number_value()) + right;
                area.stairs = {{std::min(a.x,b.x),std::min(a.y,b.y)}, {std::max(a.x,b.x),std::max(a.y,b.y)}};
                break;
            }
        }
        if (!woodland())
        {
            m_bounds.min -= 9.f;
            m_bounds.max += 9.f;
        }
        for (const auto& exit : data["exits"].array_items())
        {
            const auto& b = exit["bounds"];
            const auto point = [](const Json& p){return Vector3(float(p[0].number_value()),float(p[1].number_value()),0);};
            m_exits.push_back({{{float(b[0].number_value()),float(b[1].number_value())},
                                {float(b[2].number_value()),float(b[3].number_value())}},point(exit["door"]),point(exit["foot"])});
        }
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
                m_triggers.push_back({{t.m_center.x,t.m_center.y},t.m_id,t.m_radius});
        }
    }

    void StreetMap::track(Vector3 hero, Vector3 facing, const std::string& trigger, bool night)
    {
        m_night = night;
        m_player = {hero.x, hero.y};
        m_playerZ=hero.z;
        m_direction = {facing.x, facing.y};
        m_goal.reset();
        if (!trigger.empty())
            for (const auto& marker : m_triggers)
                if (marker.text == trigger)
                {
                    m_goal = marker.position;
                    m_radius = marker.radius;
                    break;
                }
        // Use the footprint, not jump height. A player in a shop is not on a ramp.
        m_zone = woodland() ? "北山废神社" : "商店街";
        m_floors = 0;
        for (const auto& area : m_areas)
        {
            if (!area.bounds.contains(m_player)) continue;
            switch (area.kind)
            {
                case Kind::Square: m_zone = "周末集市"; break;
                case Kind::Field: m_zone = hero.x < 0 ? "西侧荒地" : "东侧荒地"; break;
                case Kind::Ridge: m_zone = "山上步道"; break;
                case Kind::Quay: m_zone = "海边栈道"; break;
                case Kind::Ramp: m_zone = hero.y > 0 ? "北坡" : "南坡"; break;
                case Kind::Home:
                case Kind::Shop:
                    m_zone = area.kind==Kind::Home ? "住宅" : "店内";
                    if (area.floors>1 && area.storey>0)
                    {
                        m_floors = area.floors;
                        m_floor = std::clamp(1+int(std::round(hero.z/area.storey)),1,m_floors);
                    }
                    break;
                default: break;
            }
        }
    }

    void StreetMap::navigate(Vector3 hero, PhysicsScene& scene, const CharacterController& walker,const RoomActor& rooms)
    {
        m_arrived = m_goal && (*m_goal-m_player).squaredLength()+hero.z*hero.z <= m_radius*m_radius;
        if (!m_goal || m_arrived)
        {
            m_route.clear();
            m_grid.reset();
            return;
        }
        const Vector3 goal(m_goal->x,m_goal->y,0);
        const auto* nav=rooms.interior(hero);
        const float threshold=nav ? Room::cell*.5f : .4f;
        if (m_grid && (goal-m_destination).squaredLength()<threshold*threshold &&
            (hero-m_origin).squaredLength()<threshold*threshold && nav==rooms.interior(m_origin)) return;
        if (!m_grid)
            m_grid.emplace(Vector3(m_bounds.min.x,m_bounds.min.y,0),
                           int((m_bounds.max.x-m_bounds.min.x)*2)+1,int((m_bounds.max.y-m_bounds.min.y)*2)+1,.5f);
        m_origin = hero;
        m_destination = goal;
        const auto exit = std::find_if(m_exits.begin(),m_exits.end(),[&](const Exit& e) {
            return hero.z>.04f && e.bounds.contains(m_player);
        });
        std::vector<Vector3> descent;
        if (nav)
        {
            if (nav->inside(goal))
            {
                nav->route(hero,&goal,m_route);
                return;
            }
            if (!nav->route(hero,nullptr,descent)) {m_route.clear();return;}
        }
        const Vector3 start = !descent.empty()?Vector3(descent.back().x,descent.back().y,0):exit == m_exits.end() ? Vector3(hero.x,hero.y,0) : exit->foot;
        m_grid->findPath(start,goal,[&](Vector3 a,Vector3 b) {
            return walker.canTraverse(scene,a,b);
        },m_route);
        if (!descent.empty() && (start==goal || !m_route.empty()))
            m_route.insert(m_route.begin(),descent.begin(),descent.end());
        else if (exit != m_exits.end() && (start==goal || !m_route.empty()))
        {
            m_route.insert(m_route.begin(),start);
            if ((hero-exit->door).dotProduct(exit->door-start)>0) m_route.insert(m_route.begin(),exit->door);
        }
    }

    float StreetMap::remaining() const
    {
        float distance = 0;
        Vector3 p(m_player.x,m_player.y,m_playerZ);
        for (auto waypoint : m_route)
        {
            distance += (waypoint-p).length();
            p = waypoint;
        }
        return distance;
    }

    void StreetMap::draw(float x, float y, float width, float height, float taskWidth,
                         const std::vector<Vector3>& positions) const
    {
        if (m_areas.empty() || width < 320 || height < 260)
            return;
        const float compact = std::clamp(width*.215f, 156.f, 268.f);
        const float top = y + (m_overview || width-compact-24 < taskWidth ? 92.f : 48.f);
        const float room = y + height - top - (m_overview && height>=400 ? 133.f : 78.f);
        const float aspect = woodland() ? 1.f : 1.42f;
        const float size = m_overview ? std::min({width-44, room*aspect, 742.f}) : std::min(compact, room*aspect);
        if (size < 142.f) return;
        const float mapHeight = size / aspect;
        const float left = x + (m_overview ? (width-size)*.5f : width-size-24);
        m_ui.set("zone", m_overview ? (woodland() ? "北山全图" : "街区地图") : m_zone);
        m_ui.set("floor", !m_overview && m_floors ? std::to_string(m_floor)+"/"+std::to_string(m_floors)+"F" : "");
        m_ui.set("hint", Text::get(m_overview ? "map.close" : "quick.map"));
        m_ui.set("fontSize", m_overview && size>480 ? 16 : 13);
        m_ui.set("mapHeight", mapHeight);
        m_ui.custom("terrain",[this,&positions](GameCanvas& draw, UIRect area) { terrain(draw,area,positions); });
        m_ui.draw({left-6,top-30},{size+12,mapHeight+36},false);
    }

    void StreetMap::terrain(GameCanvas& draw, UIRect area, const std::vector<Vector3>& positions) const
    {
        const float left = area.pos.x, top = area.pos.y, size = area.size.x;
        const float right = left+size, bottom = top+area.size.y;
        const MinimapView view(m_bounds, {{left,top},{right,bottom}}, m_player, m_overview || woodland() ? 1.f : 2.15f);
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
        if (m_overview && size>352)
        {
            draw.triangle({left+92,top-21},{left+97,top-10},{left+87,top-10},mint);
            text(left+102,top-22,mint,"自己");
            if (positions.size()>1)
            {
                draw.circle({left+159,top-15},3.2f,paper);
                text(left+168,top-22,paper,"居民");
            }
            if (m_goal)
            {
                const float cx=left+220, cy=top-15;
                draw.quad({cx,cy-5},{cx+5,cy},{cx,cy+5},{cx-5,cy},gold);
                text(cx+10,top-22,gold,"目标");
            }
        }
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
                case Kind::Forest: canvas.area(b,rgba(104,142,103,255),border); break;
                case Kind::Trail: canvas.area(b,road); break;
                case Kind::Field:
                    canvas.area(b,rgba(189,158,98,255),border);
                    for (float a=b.min.x+2; a<b.max.x; a+=2)
                        canvas.area({{a,b.min.y},{a+.14f,b.max.y}},border);
                    for (float a=b.min.y+2; a<b.max.y; a+=2)
                        canvas.area({{b.min.x,a},{b.max.x,a+.14f}},border);
                    break;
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
                    if (area.floors>1 && b.contains(m_player)) canvas.area(area.stairs,mint,border);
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
        auto from = view.project(m_player);
        for (auto step : m_route)
        {
            const auto to = view.project({step.x,step.y});
            const auto d = to-from;
            if (d.length()>.01f)
            {
                const auto n = Vector2(-d.y,d.x)/d.length();
                draw.quad(from-n*3,from+n*3,to+n*3,to-n*3,ink);
                draw.quad(from-n*1.6f,from+n*1.6f,to+n*1.6f,to-n*1.6f,gold);
            }
            from = to;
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
