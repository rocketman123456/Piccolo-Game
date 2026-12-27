#include "farm.h"
#include "item_catalog.h"
#include "construction_grid.h"
#include "runtime/core/math/grid.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/camera/camera_component.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/component/transform/transform_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/render_camera.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/story/story.h"
#include "runtime/function/ui/game_canvas.h"
#include "runtime/function/ui/world_overlay.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        const std::string folder = "asset/objects/narusaka/";
    }

    Farm::Farm(std::filesystem::path directory) : target(plots.end())
    {
        if (!directory.empty()) saveFile=directory/"kitayama-v2.json";
    }

    void Farm::bind(Level& level, StoryRuntime& story)
    {
        state=&story;
        const bool first=inv.defs.empty();
        std::string error;
        if (first && !inv.load(g_runtime_global_context.m_asset_manager->getFullPath("asset/items.json"),error))
            throw std::runtime_error(error);
        loadUI();
        story.signal("script","farm.start");
        sync();
        hero=level.getCurrentActiveCharacter().lock()->getObject();
        hero.lock()->tryGetComponent(CameraComponent)->setInitialPitch(Radian(.68f));
        for (const auto& [_,object] : level.getAllGObjects())
        {
            const auto& name=object->getName();
            if (name=="KitayamaSaleLid") lid=object;
            else if (name=="KitayamaHeldTool")
            {
                prop=object;
                object->tryGetComponent(MeshComponent)->setVisible(false);
            }
            if (name.rfind("KitayamaPlot_",0)!=0) continue;
            const auto p=object->tryGetComponent(TransformComponent)->getPosition();
            auto& plot=plots[{fieldAxis.index(p.x),fieldAxis.index(p.y)}];
            if (plot.object.lock()) throw std::runtime_error("Duplicate KitayamaPlot_ near "+std::to_string(p.x));
            plot.object=object;
            if (plot.cleared || plot.tilled) plot.refresh();
            else
            {
                const auto& path=object->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front().m_obj_file_ref;
                if (path.find("PlotStone")!=std::string::npos) plot.obstacle=Stone;
                else if (path.find("PlotBranch")!=std::string::npos || path.find("PlotStump")!=std::string::npos) plot.obstacle=Wood;
            }
        }
        if (!plots.empty() && !pendingPlots.is_null())
        {
            if (!restorePlots(pendingPlots)) message("田地数据与当前地图不兼容");
            pendingPlots=Json();
        }
        if (first)
        {
            if (!saveFile.empty()) restore();
            else for (int i=0;i<int(inv.defs.size());++i)
                if (inv.defs[i].grant && !change(Item(i),inv.defs[i].grant)) message("背包空间不足，无法发放试玩物品");
            revision=story.revision();
        }
    }

    void Farm::detach()
    {
        close();
        if (!save()) LOG_ERROR("无法保存北山进度");
        for (auto& [cell,plot] : plots)
        {
            if (plot.tilled || plot.cleared)
                if (auto obj=plot.object.lock())
                {
                    auto* mesh=obj->tryGetComponent(MeshComponent);
                    mesh->setSkin(mesh->resource().m_sub_meshes.front());
                }
            plot.object.reset();
        }
        if (action)
            if (auto actor=hero.lock()) actor->tryGetComponent(AnimationComponent)->setPaused(false);
        if (auto obj=prop.lock())
        {
            auto* mesh=obj->tryGetComponent(MeshComponent);
            mesh->setSkin(mesh->resource().m_sub_meshes.front());
            mesh->setVisible(true);
            obj->tryGetComponent(TransformComponent)->restoreAuthoredPose();
        }
        if (auto obj=lid.lock()) obj->tryGetComponent(TransformComponent)->restoreAuthoredPose();
        prop.reset();
        held=Empty;
        hero.reset();
        lid.reset();
        action.reset();
        target=plots.end();
        lidPhase=0;
        state=nullptr;
    }

    void Farm::Plot::refresh() const
    {
        auto obj=object.lock();
        if (!obj) return;
        const char* model = !tilled ? "PlotSoil" : growth==2 ? species->model :
            crop==Empty ? (wet ? "FarmWet" : "FarmDry") : growth==0 ? (wet ? "FarmSeedWet" : "FarmSeedDry") :
            (wet ? "FarmSproutWet" : "FarmSproutDry");
        SubMeshRes skin;
        skin.m_obj_file_ref=folder+"Kitayama"+model+".obj";
        obj->tryGetComponent(MeshComponent)->setSkin(skin);
    }

    int Farm::money() const { return state->money(); }

    void Farm::refill()
    {
        int added=0;
        for (const auto& c:crops)
        {
            const auto seed=c.seed;
            const int n=c.refill-inv.count(seed);
            if (n>0 && change(seed,n)) added+=n;
        }
        message(added ? "领到种子 ×"+std::to_string(added) : "种子已备齐");
    }

    void Farm::message(std::string text)
    {
        notice=std::move(text);
        timeout=2.f;
    }

    void Farm::open(bool sale)
    {
        opening=false;
        bag=true;
        selling=sale;
        notice.clear();
        auto& window=g_runtime_global_context.m_window_system;
        captured=window->getFocusMode();
        window->setFocusMode(false);
    }

    void Farm::close()
    {
        if (bag)
        {
            if (captured && !g_is_editor_mode) g_runtime_global_context.m_window_system->setFocusMode(true);
            ui.hide();
            ui.show();
        }
        bag=selling=opening=use=false;
        dragging=hovered=-1;
        inv.tray={};
        storage=false;
        page=filter=tradeRow=0;
        notice.clear();
    }

    bool Farm::key(int key)
    {
        if (modal())
        {
            if (key==GLFW_KEY_ESCAPE && dragging>=0) dragging=-1;
            else if (key==GLFW_KEY_B || key==GLFW_KEY_ESCAPE) close();
            else if (bag && dragging<0) menu(key);
            return true;
        }
        if (action) return true;
        if (key==GLFW_KEY_B) open(false);
        else if (key>=GLFW_KEY_1 && key<=GLFW_KEY_8) inv.selected=key-GLFW_KEY_1;
        else if (key==GLFW_KEY_R && inv.slots[inv.selected].item==Soup) eat(inv.selected);
        else if (key==GLFW_KEY_R || key==GLFW_KEY_E) { automatic=key==GLFW_KEY_E; use=true; }
        else return false;
        return true;
    }

    void Farm::animate(const char* name,Item tool)
    {
        phase=0;
        action=AnimationManager::tryLoadAnimation(folder+"farm_"+name+".animation_clip.json");
        auto actor=hero.lock();
        auto* body=actor->tryGetComponent(TransformComponent);
        const auto pos=body->getPosition();
        const auto [x,y]=target->first;
        body->setRotation(Quaternion(Radian(std::atan2(x-pos.x,pos.y-y)),Vector3::UNIT_Z));
        if (action && tool!=Empty && !prop.expired())
        {
            held=tool;
            constexpr const char* names[]={"Hoe","Axe","Pick","Can"};
            SubMeshRes skin;
            skin.m_obj_file_ref=folder+"KitayamaHand"+names[held]+".obj";
            prop.lock()->tryGetComponent(MeshComponent)->setSkin(skin);
        }
    }

    void Farm::poseTool(GObject& actor)
    {
        const auto& skeleton=actor.tryGetComponent(AnimationComponent)->getSkeleton();
        for (int i=0;i<skeleton.getBonesCount();++i)
        {
            const auto& bone=skeleton.getBones()[i];
            if (bone.getName()!="RElbow") continue;
            auto* body=actor.tryGetComponent(TransformComponent);
            const auto grip=bone._getDerivedPosition()+bone._getDerivedOrientation()*Vector3(0,0,-.27f);
            const float bend=std::sin(phase*3.14159265f);
            const float pitch=held==Can ? .65f*bend : 1.15f*bend-1.28f*std::sin(phase*6.2831853f);
            auto obj=prop.lock();
            auto* pose=obj->tryGetComponent(TransformComponent);
            pose->setPosition(body->getPosition()+body->getRotation()*grip);
            pose->setRotation(body->getRotation()*Quaternion(Radian(pitch),Vector3::UNIT_X));
            obj->tryGetComponent(MeshComponent)->setVisible(true);
            break;
        }
    }

    void Farm::work(Plot& p)
    {
        int index=inv.selected;
        if (automatic && p.growth!=2)
        {
            const Item required=p.obstacle==Wood ? Axe : p.obstacle==Stone ? Pick : !p.tilled ? Hoe :
                p.crop!=Empty ? Can : Empty;
            if (required!=Empty)
            {
                index=0;
                while (index<inv.capacity && inv.slots[index].item!=required) ++index;
                if (index==inv.capacity) return message(std::string("请从仓库取回")+label(required));
            }
        }
        auto& stack=inv.slots[index];
        const Item tool=stack.item;
        const bool worn=tool>=Hoe && tool<=Can && stack.durability==0;
        if (p.growth==2)
        {
            if (!change(p.crop,1,p.quality)) return message("背包已满");
            p.quality=0;
            message(std::string(label(p.crop))+" +1  ·  神社东侧可出售");
            p.crop=Empty;
            p.species=nullptr;
            p.growth=0;
            animate("harvest");
        }
        else if (worn) return message("工具已损坏 · 背包中按 T 维修");
        else if (p.obstacle!=Empty)
        {
            if (tool!=(p.obstacle==Wood ? Axe : Pick)) return message(p.obstacle==Wood ? "用斧头清理木料" : "用十字镐清理石块");
            if (!change(p.obstacle,1)) return message("背包已满");
            message(std::string(label(p.obstacle))+" +1");
            p.obstacle=Empty;
            p.cleared=true;
            --stack.durability;
            animate("strike",tool);
        }
        else if (!p.tilled)
        {
            if (tool!=Hoe) return message("先用锄头翻土");
            p.tilled=true;
            --stack.durability;
            animate("strike",tool);
        }
        else if (tool==Can)
        {
            if (p.wet) return message("土壤已湿润");
            p.wet=true;
            --stack.durability;
            if (p.crop!=Empty) growing.push_back(&p);
            animate("water",tool);
        }
        else if (p.crop!=Empty) return message(p.wet ? "正在生长" : "需要浇水");
        else if (tool!=Empty && !inv.defs[tool].crop.empty())
        {
            if (!change(tool,-1)) return message("到西侧工具架补领种子");
            p.species=cropFor(inv.defs[tool].crop);
            p.crop=p.species->produce;
            p.quality=int(inv.equipped.item==Apron)+int(energy>0);
            if (energy>0) --energy;
            if (p.wet) growing.push_back(&p);
            animate("sow");
        }
        else return message("选择种子播种，或先用洒水壶浇水");
        p.refresh();
    }

    void Farm::tick(Level& level,float dt)
    {
        if (state->revision()!=revision) sync();
        if (timeout>0 && (timeout-=dt)<=0) notice.clear();
        if (bag) return;
        if (!action && !opening)
            for (const auto& event : level.getInteractionEvents())
            {
                if (event.kind!=InteractionEvent::Kind::Inspect) continue;
                if (event.id=="kitayama.sale") opening=true;
                if (event.id=="kitayama.tools") refill();
            }
        if (opening || lidPhase>0)
        {
            lidPhase=std::clamp(lidPhase+(opening ? dt : -dt)/.48f,0.f,1.f);
            const float angle=-1.85f*lidPhase*lidPhase*(3-2*lidPhase);
            if (auto obj=lid.lock()) obj->tryGetComponent(TransformComponent)->setRotation(Quaternion(Radian(angle),Vector3::UNIT_X));
            if (opening && lidPhase==1) open(true);
        }
        if (modal()) { hint="正在打开售卖箱…"; use=false; return; }
        for (size_t i=0;i<growing.size();)
        {
            auto& p=*growing[i];
            if ((p.elapsed+=dt)<p.duration()) { ++i; continue; }
            p.elapsed=0;
            p.wet=false;
            ++p.growth;
            p.refresh();
            growing[i]=growing.back();
            growing.pop_back();
        }
        if (action)
        {
            auto actor=hero.lock();
            auto* anim=actor->tryGetComponent(AnimationComponent);
            phase+=dt/.72f;
            if (phase<1)
            {
                anim->poseGesture(action,phase);
                if (held!=Empty) poseTool(*actor);
            }
            else
            {
                anim->setPaused(false);
                action.reset();
                if (held!=Empty) prop.lock()->tryGetComponent(MeshComponent)->setVisible(false);
                held=Empty;
            }
        }
        const auto player=level.getCurrentActiveCharacter().lock();
        if (!action)
        {
            const auto scene = level.getPhysicsScene().lock();
            const InteractionView view {player->getPosition(), player->getRotation()*Vector3::NEGATIVE_UNIT_Y, scene.get()};
            const auto aim = view.foot + view.forward * .9f;
            const Cell cell{fieldAxis.index(aim.x),fieldAxis.index(aim.y)};
            target = plots.find(cell);
            if (target != plots.end() && !view.canReach({fieldAxis.center(cell.first),fieldAxis.center(cell.second),0})) target = plots.end();
        }
        hint.clear();
        if (target==plots.end())
        {
            if (use) message("靠近参道两侧的荒地，面向目标田格");
            hint="参道两侧可耕种  ·  神社东侧可卖货";
        }
        else
        {
            auto& p=target->second;
            if (use) work(p);
            {
                if (p.growth==2) hint=std::string(label(p.crop))+"成熟  ·  [E] 收获";
                else if (p.crop!=Empty)
                {
                    hint=std::string(label(p.crop))+(p.growth ? "幼苗" : "种子");
                    if (p.wet) hint+="  ·  "+std::to_string(int(std::ceil(p.duration()-p.elapsed)))+" 秒后"+(p.growth ? "成熟" : "发芽");
                    else hint+="  ·  缺水  [E] 洒水壶浇水";
                }
                else if (p.obstacle!=Empty) hint=p.obstacle==Wood ? "[E] 斧头清理木料" : "[E] 十字镐清理石块";
                else if (!p.tilled) hint="[E] 锄头翻土";
                else if (const auto seed=inv.slots[inv.selected].item; seed!=Empty && !inv.defs[seed].crop.empty())
                    hint=std::string("[E] 播种 · ")+label(seed);
                else hint="选择种子后按 [E] 播种";
            }
        }
        use=false;
    }

    void Farm::drawTarget(float x,float y,float w,float h) const
    {
        if (target==plots.end() || modal()) return;
        auto camera=g_runtime_global_context.m_render_system->getRenderCamera();
        const auto vp=camera->getPersProjMatrix()*camera->getViewMatrix();
        const auto [ix,iy]=target->first;
        GameCanvas canvas;
        for (float dx : {-1.f,1.f}) for (float dy : {-1.f,1.f})
        {
            auto point=[&](float a,float b) {
                constexpr float half=fieldAxis.pitch/2;
                return projectLabel(vp,{fieldAxis.center(ix)+half*a*dx,fieldAxis.center(iy)+half*b*dy,.09f},{x,y},{w,h});
            };
            for (bool vertical : {false,true})
            {
                auto a=point(.97f,.97f), b=point(.91f,.91f);
                auto c=point(vertical?.97f:.57f,vertical?.57f:.97f), d=point(vertical?.91f:.57f,vertical?.57f:.91f);
                if (a && b && c && d) canvas.quad(*a,*c,*d,*b,rgba(255,232,128,230));
            }
        }
    }
}
