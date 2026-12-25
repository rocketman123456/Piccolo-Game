#include "editor/include/navigation_overlay.h"
#include "editor/include/story_editor.h"
#include "story_editor_document.h"
#include "runtime/function/controller/character_controller.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/physics/physics_scene.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/function/render/render_camera.h"
#include <imgui.h>

namespace Piccolo
{
    void NavigationOverlay::draw(const std::shared_ptr<Level>& level, const StoryEditor& story,
                                 const GObject* selected, const RenderCamera& camera, ImVec2 start, ImVec2 size)
    {
        auto physics = level->getPhysicsScene().lock();
        if (!physics)
            return;
        const auto& url = level->getStoryUrl();
        const auto* draft = story.residentDraft(url);
        const bool changed = m_level.lock() != level;
        if (changed || (m_using_draft && !draft))
        {
            StoryDocument document;
            Json root, map;
            m_residents = document.load(url, root, m_error) ? root["residents"] : Json();
            const auto& path = root["minimap"].string_value();
            if (!path.empty()) g_runtime_global_context.m_asset_manager->loadJson(path, map);
            m_surfaces = map["navigation"];
            m_coverage.clear();
        }
        if (draft)
        {
            m_residents = *draft;
            m_error.clear();
        }
        m_using_draft = draft != nullptr;
        m_level = level;
        if (changed || m_revision != physics->geometryRevision())
        {
            m_districts.clear();
            m_coverage.clear();
            m_revision = physics->geometryRevision();
        }

        const auto& residents = m_residents.object_items();
        const bool solo = selected && contains(selected->getName());
        constexpr float step = ResidentArea::spacing;
        const bool global = !solo && !m_surfaces.array_items().empty();
        if (global && m_coverage.empty())
        {
            const CharacterController walker(Capsule {});
            std::vector<PhysicsHitInfo> hits;
            for (const auto& surface : m_surfaces.array_items())
            {
                const auto& v = surface.array_items();
                // Sample in a frame where the slope rises along the row axis.
                const bool along_x = v.size()==7 && v[6].string_value()=="x";
                if (v.size()!=6 && !along_x) continue;
                const float left=v[along_x ? 1 : 0].number_value(), bottom=v[along_x ? 0 : 1].number_value();
                const float right=v[along_x ? 3 : 2].number_value(), top=v[along_x ? 2 : 3].number_value();
                const float z0=v[4].number_value(), z1=v[5].number_value();
                const double nx=std::ceil((right-left)/step), ny=std::ceil((top-bottom)/step);
                if (!(nx>0 && ny>0 && nx*ny<=1'000'000)) continue;
                const auto height = [&](float y) { return z0+(z1-z0)*((y-bottom)/(top-bottom)); };
                for (int row=0; row<ny; ++row)
                {
                    const float y0=bottom+row*step, y1=std::min(y0+step,top);
                    const float y=(y0+y1)*.5f, z=height(y);
                    const auto first=m_coverage.size();
                    for (int col=0; col<nx; ++col)
                    {
                        const float x0=left+col*step, x1=std::min(x0+step,right);
                        const float x=(x0+x1)*.5f;
                        const Vector3 foot=along_x ? Vector3(y,x,z) : Vector3(x,y,z);
                        const bool clear=walker.canTraverse(*physics,foot,foot) &&
                            physics->raycast(foot+Vector3(0,0,.08f),-Vector3::UNIT_Z,.16f,hits) &&
                            hits.front().hit_normal.z>=.9f;
                        if (m_coverage.size()!=first && m_coverage.back().clear==clear)
                            m_coverage.back().right=x1;
                        else
                            m_coverage.push_back({x0,x1,y0,y1,height(y0),height(y1),clear,along_x});
                    }
                }
            }
        }
        size_t count = 0;
        bool invalid = false;
        for (const auto& [id, object] : level->getAllGObjects())
        {
            const auto& name = object->getName();
            const auto it = residents.find(name);
            if (it == residents.end() || !it->second.is_object() || !object->tryGetComponent(AnimationComponent))
                continue;
            const auto* pose = object->tryGetComponent(TransformComponent);
            if (!pose)
                continue;
            const auto spawn = pose->getAuthoredTransform().m_position;
            const ResidentArea area(spawn, it->second);
            if (!area.valid())
            {
                invalid = true;
                continue;
            }
            if (count == m_districts.size())
                m_districts.push_back({name, spawn, area, {}});
            auto& district = m_districts[count++];
            if (district.name != name || district.spawn != spawn || district.area.center != area.center ||
                district.area.range != area.range || district.area.width != area.width)
                district = {name, spawn, area, {}};
            if (global || (solo && object.get() != selected) || !district.strips.empty())
                continue;

            // Test the same capsule at A* nodes, merging adjacent samples of equal clearance.
            const CharacterController walker(Capsule {});
            const auto origin = area.origin();
            for (int row = 0; row < area.rows(); ++row)
            {
                const float y = origin.y + row * step;
                const auto first = district.strips.size();
                for (int col = 0; col < area.columns(); ++col)
                {
                    const float x = origin.x + col * step;
                    const Vector3 foot(x, y, spawn.z);
                    const bool clear = walker.canTraverse(*physics, foot, foot);
                    if (district.strips.size() != first && district.strips.back().clear == clear)
                        district.strips.back().right = x + step / 2;
                    else
                        district.strips.push_back({x-step/2, x+step/2, y-step/2, y+step/2, spawn.z, spawn.z, clear});
                }
            }
        }
        m_districts.erase(m_districts.begin() + count, m_districts.end());

        auto* draw = ImGui::GetWindowDrawList();
        const auto vp = camera.getPersProjMatrix() * camera.getLookAtMatrix();
        const auto project = [&](Vector4 p) {
            return ImVec2(start.x + (p.x / p.w + 1) * size.x * .5f, start.y + (p.y / p.w + 1) * size.y * .5f);
        };
        constexpr float near = .05f;
        constexpr auto gold = IM_COL32(255, 205, 99, 245);
        constexpr auto green = IM_COL32(50, 222, 162, 255);
        constexpr auto red = IM_COL32(255, 99, 91, 255);
        constexpr auto panel = IM_COL32(13, 24, 32, 226);
        const auto flags = draw->Flags;
        draw->Flags &= ~ImDrawListFlags_AntiAliasedFill;
        const auto rect = [&](const Strip& strip, bool outline = false) {
                const auto [x0,x1,y0,y1,z0,z1,clear,along_x] = strip;
                const auto color = outline ? gold : clear ? IM_COL32(50,222,162,48) : IM_COL32(255,99,91,92);
                const auto corner = [&](float x,float y,float z) {
                    return vp * (strip.along_x ? Vector4(y,x,z,1) : Vector4(x,y,z,1));
                };
                const Vector4 corners[] = {corner(x0,y0,z0),corner(x1,y0,z0),corner(x1,y1,z1),corner(x0,y1,z1)};
                // Clip before dividing by w, including when the camera is inside the area.
                ImVec2 polygon[6];
                int n = 0;
                auto a = corners[3];
                for (auto b : corners)
                {
                    if ((a.w >= near) != (b.w >= near))
                        polygon[n++] = project(a + (b - a) * ((near - a.w) / (b.w - a.w)));
                    if (b.w >= near)
                        polygon[n++] = project(b);
                    a = b;
                }
                if (n < 3)
                    return;
                if (outline)
                    draw->AddPolyline(polygon, n, color, 1.8f, ImDrawFlags_Closed);
                else
                    draw->AddConvexPolyFilled(polygon, n, color);
        };
        if (global)
            for (const auto& strip : m_coverage) rect(strip);
        for (const auto& district : m_districts)
        {
            if (solo && district.name != selected->getName()) continue;
            if (!global)
                for (const auto& strip : district.strips) rect(strip);
            const auto& area = district.area;
            const auto c = area.center;
            rect({c.x-area.range,c.x+area.range,c.y-area.width,c.y+area.width,c.z,c.z,true},true);
            const auto clip = vp * Vector4(district.spawn, 1.f);
            if (clip.w < near)
                continue;
            const auto p = project(clip);
            const auto* label = district.name.c_str();
            const auto text = ImGui::CalcTextSize(label);
            draw->AddCircleFilled(p, 4, gold);
            draw->AddRectFilled({p.x+6,p.y-text.y-6}, {p.x+text.x+18,p.y+2}, panel, 4);
            draw->AddText({p.x+12,p.y-text.y-2}, gold, label);
        }
        draw->Flags = flags;
        const char* status = !m_error.empty() ? m_error.c_str() : invalid ? "Invalid resident area" :
                             !count && !global ? "No resident navigation areas" : nullptr;
        const ImVec2 pos(start.x+12, start.y+12);
        const float row = ImGui::GetTextLineHeight()+5;
        const auto item = [&](int i, ImU32 color, const char* text) {
            draw->AddText({pos.x+10,pos.y+6+i*row}, color, text);
        };
        draw->AddRectFilled(pos, {pos.x+(status ? ImGui::CalcTextSize(status).x+20 : 166),
                                  pos.y+9+(status ? 1 : 3)*row}, panel, 5);
        if (status)
            item(0, red, status);
        else
        {
            item(0, gold, solo ? selected->getName().c_str() : global ? "District navigation" : "Roaming bounds");
            item(1, green, "Clear  /  0.4 m");
            item(2, red, "Blocked");
        }
    }
} // namespace Piccolo
