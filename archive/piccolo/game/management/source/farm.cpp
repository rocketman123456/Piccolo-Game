#include "farm.h"
#include "game_controls.h"
#include "runtime/function/audio/audio_system.h"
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
#include "runtime/function/story/story.h"
#include "runtime/function/ui/game_canvas.h"
#include "runtime/function/ui/world_overlay.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include <GLFW/glfw3.h>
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
        hovered=Controls::usingPad()?inv.selected:-1;
        notice.clear();
    }

    void Farm::close()
    {
        if (bag)
        {
            ui.hide();
            ui.show();
        }
        if (selling || opening)
            if (auto audio=g_runtime_global_context.m_audio_system) audio->play("asset/audio/storage_close.wav");
        bag=selling=opening=use=false;
        dragging=hovered=-1;
        inv.tray={};
        storage=false;
        page=filter=tradeRow=0;
        listOpen=false;
        notice.clear();
    }

    void Farm::useHeld()
    {
        if (busy()) return;
        const Item item=inv.slots[inv.selected].item;
        if (item==Soup) eat(inv.selected);
        else { automatic=false; use=true; }
    }

    // The catalog "action" of the tool that clears this plot state, and the verb it grants.
    // heldHint() reports them and work() enforces them, so a shown hint always executes.
    const char* Farm::actionFor(const Plot& p)
    {
        if (p.obstacle==Wood) return "chop";
        if (p.obstacle==Stone) return "mine";
        if (!p.tilled) return "hoe";
        return nullptr;
    }
    const char* Farm::verbFor(const Plot& p)
    {
        if (p.obstacle==Wood) return "清理木料";
        if (p.obstacle==Stone) return "清理石块";
        return "翻土";
    }
    // Display name of the first catalog item carrying this action.
    const char* Farm::toolLabel(const char* action) const
    {
        for (const auto& def:inv.defs) if (def.action==action) return def.name.c_str();
        return action;
    }

    std::string Farm::heldHint() const
    {
        if (busy()) return {};
        const Item held=inv.slots[inv.selected].item;
        if (held==Soup) return energy ? std::string() : std::string("饮用");
        if (target==plots.end()) return {};
        const auto& p=target->second;
        if (p.growth==2) return "收获";
        if (held==Empty) return {};
        const auto& action=inv.defs[held].action;
        if (!action.empty() && !inv.slots[inv.selected].durability) return {};
        if (const char* needed=actionFor(p)) return action==needed ? verbFor(p) : "";
        if (action=="water" && !p.wet) return "浇水";
        if (p.tilled && p.crop==Empty && !inv.defs[held].crop.empty()) return std::string("播种 · ")+label(held);
        return {};
    }

    bool Farm::command(Controls::Request request)
    {
        using Action=Controls::Action;
        const int key=request.key;
        if (modal())
        {
            switch (request.action)
            {
            case Action::Cancel:
                if (dragging>=0) dragging=-1;
                else if (listOpen) listOpen=false;
                else close();
                return true;
            case Action::Menu: case Action::Local: case Action::Confirm: case Action::Up: case Action::Down:
            case Action::Left: case Action::Right: case Action::Inventory: case Action::Trade:
                if (request.action==Action::Menu && bag) { if (listOpen) listOpen=false; else openActions(); }
                else menu(request.action==Action::Local ? key : request.action==Action::Up ? GLFW_KEY_UP :
                          request.action==Action::Down ? GLFW_KEY_DOWN : request.action==Action::Left ? GLFW_KEY_LEFT :
                          request.action==Action::Right ? GLFW_KEY_RIGHT : request.action==Action::Confirm ? GLFW_KEY_E :
                          request.action==Action::Inventory ? GLFW_KEY_B : request.action==Action::Trade ? GLFW_KEY_S : key);
                return true;
            default: return true;
            }
        }
        if (action || use)
        {
            // A running gesture swallows everything except Cancel, which interrupts it.
            if (request.action==Action::Cancel) { interrupt(); return true; }
            return true;
        }
        switch (request.action)
        {
        case Action::Inventory: open(false); return true;
        case Action::Interact: case Action::Confirm: automatic=true; use=true; return true;
        case Action::UseHeld: useHeld(); return true;
        case Action::PreviousSlot: scroll(1); return true;
        case Action::NextSlot: scroll(-1); return true;
        case Action::Cancel: return false;
        case Action::Local:
            if (key>=GLFW_KEY_1 && key<=GLFW_KEY_8) { inv.selected=key-GLFW_KEY_1; return true; }
            return false;
        case Action::Menu: return false;
        default: return false;
        }
    }

    void Farm::interrupt()
    {
        use=false;
        if (!action) return;
        action.reset();
        phase=0;
        if (auto actor=hero.lock()) actor->tryGetComponent(AnimationComponent)->setPaused(false);
        if (held!=Empty)
        {
            if (auto obj=prop.lock()) obj->tryGetComponent(MeshComponent)->setVisible(false);
            held=Empty;
        }
    }

    HeldItem Farm::heldItem() const
    {
        const Item item=inv.slots[inv.selected].item;
        if (item==Empty) return {};
        return {HeldItem::Kind::Item,inv.defs[item].id,heldHint()};
    }

    std::string Farm::targetId() const
    {
        if (target==plots.end()) return {};
        return "plot."+std::to_string(target->first.first)+"."+std::to_string(target->first.second);
    }

    Piccolo::Vector3 Farm::targetPosition() const
    {
        if (target==plots.end()) return {};
        const auto [x,y]=target->first;
        return {fieldAxis.center(x),fieldAxis.center(y),0};
    }

    void Farm::animate(const char* name,Item tool)
    {
        phase=0;
        action=AnimationManager::tryLoadAnimation(folder+"farm_"+name+".animation_clip.json");
        if (!action) return work(target->second,true);
        auto actor=hero.lock();
        auto* body=actor->tryGetComponent(TransformComponent);
        const auto pos=body->getPosition();
        const auto [x,y]=target->first;
        body->setRotation(Quaternion(Radian(std::atan2(fieldAxis.center(x)-pos.x,pos.y-fieldAxis.center(y))),Vector3::UNIT_Z));
        if (action && tool!=Empty && !prop.expired())
        {
            held=tool;
            constexpr const char* names[]={"Hoe","Axe","Pick","Can"};
            SubMeshRes skin;
            skin.m_obj_file_ref=folder+"KitayamaHand"+names[held]+".obj";
            const float scale=actor->tryGetComponent(MeshComponent)->skinHeightScale();
            skin.m_transform.m_scale={scale,scale,scale};
            prop.lock()->tryGetComponent(MeshComponent)->setSkin(skin);
        }
    }

    void Farm::poseTool(GObject& actor)
    {
        auto obj=prop.lock();
        auto* mesh=obj->tryGetComponent(MeshComponent);
        // Draw only after the hands close on the shaft, before they separate again.
        mesh->setVisible(phase>=.14f && phase<=.87f);
        if (!mesh->isVisible()) return;
        const auto& skeleton=actor.tryGetComponent(AnimationComponent)->getSkeleton();
        Vector3 right,left;
        for (int i=0;i<skeleton.getBonesCount();++i)
        {
            const auto& bone=skeleton.getBones()[i];
            if (bone.getName()!="RElbow" && bone.getName()!="LElbow") continue;
            auto& palm=bone.getName()=="RElbow"?right:left;
            palm=bone._getDerivedPosition()+bone._getDerivedOrientation()*Vector3(0,0,-.269f);
        }
        // Both palms define the shaft. Keep the edge in the swing plane even above the head.
        const auto back=(right-left).normalisedCopy();
        const auto up=Vector3::UNIT_X.crossProduct(back).normalisedCopy();
        const auto* body=actor.tryGetComponent(TransformComponent);
        auto* pose=obj->tryGetComponent(TransformComponent);
        pose->setPosition(body->getPosition()+body->getRotation()*(right*mesh->skinHeightScale()));
        pose->setRotation(body->getRotation()*Quaternion(back.crossProduct(up),back,up));
    }

    void Farm::work(Plot& p,bool commit)
    {
        int index=inv.selected;
        if (automatic && p.growth!=2)
        {
            // Find any held tool whose catalog action clears this plot (or waters a dry crop).
            const char* needed=actionFor(p);
            if (!needed && p.crop!=Empty && !p.wet) needed="water";
            if (needed)
            {
                index=0;
                while (index<inv.capacity && (inv.slots[index].item==Empty || inv.defs[inv.slots[index].item].action!=needed)) ++index;
                if (index==inv.capacity) return message(std::string("请从仓库取回")+toolLabel(needed));
            }
        }
        auto& stack=inv.slots[index];
        const Item tool=stack.item;
        const std::string_view toolAction=tool==Empty ? "" : inv.defs[tool].action.c_str();
        const bool worn=!toolAction.empty() && stack.durability==0;
        if (p.growth==2)
        {
            if (!commit) return animate("harvest");
            if (!change(p.crop,1,p.quality)) return message("背包已满");
            p.quality=0;
            message(std::string(label(p.crop))+" +1  ·  神社东侧可出售");
            p.crop=Empty;
            p.species=nullptr;
            p.growth=0;
        }
        else if (worn) return message("工具已损坏 · 请在背包中维修");
        else if (const char* needed=actionFor(p))
        {
            if (toolAction==needed && !commit) return animate(toolAction=="chop" ? "axe" : toolAction=="mine" ? "pick" : "hoe",tool);
            if (toolAction!=needed) return message(std::string("用")+toolLabel(needed)+(p.obstacle==Wood ? "清理木料" : p.obstacle==Stone ? "清理石块" : "翻土"));
            if (p.obstacle!=Empty)
            {
                if (!change(p.obstacle,1)) return message("背包已满");
                message(std::string(label(p.obstacle))+" +1");
                p.obstacle=Empty;
                p.cleared=true;
            }
            else p.tilled=true;
            --stack.durability;
        }
        else if (toolAction=="water")
        {
            if (p.wet) return message("土壤已湿润");
            if (!commit) return animate("water",tool);
            p.wet=true;
            --stack.durability;
            if (p.crop!=Empty) growing.push_back(&p);
        }
        else if (p.crop!=Empty) return message(p.wet ? "正在生长" : "需要浇水");
        else if (tool!=Empty && !inv.defs[tool].crop.empty())
        {
            if (!commit) return animate("sow");
            if (!change(tool,-1)) return message("到西侧工具架补领种子");
            p.species=cropFor(inv.defs[tool].crop);
            p.crop=p.species->produce;
            p.quality=int(inv.equipped.item==Apron)+int(energy>0);
            if (energy>0) --energy;
            if (p.wet) growing.push_back(&p);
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
                if (event.id=="kitayama.sale" && !opening)
                {
                    opening=true;
                    if (auto audio=g_runtime_global_context.m_audio_system) audio->play("asset/audio/storage_open.wav");
                }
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
                // Commit only on completion. Growth still counts time from the start of the gesture.
                const auto count=growing.size();
                work(target->second,true);
                if (growing.size()>count) growing.back()->elapsed=phase*.72f;
                anim->setPaused(false);
                action.reset();
                if (held!=Empty) prop.lock()->tryGetComponent(MeshComponent)->setVisible(false);
                held=Empty;
            }
        }
        const auto player=level.getCurrentActiveCharacter().lock();
        if (!action && !use)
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
        if (held==Can && phase>.32f && phase<.81f)
        {
            const auto can=prop.lock();
            const auto* pose=can->tryGetComponent(TransformComponent);
            const auto scale=can->tryGetComponent(MeshComponent)->skinHeightScale();
            const auto rose=pose->getPosition()+pose->getRotation()*(Vector3(0,-.595f,-.10f)*scale);
            for (int i=0;i<24;++i)
            {
                const float t=std::fmod((phase-.32f)*4+i/24.f,1.f);
                if (t>(phase-.32f)*4 || t<(phase-.56f)*4) continue;
                const auto drop=rose+Vector3((.04f+.16f*t)*std::sin(i*2.4f),(.04f+.16f*t)*std::cos(i*2.4f),
                                             (.09f-rose.z)*t*(.4f+.6f*t));
                if (auto p=projectLabel(vp,drop,{x,y},{w,h}))
                    canvas.circle(*p,h/540.f,i%3?rgba(116,216,241,205):rgba(226,253,255,230));
            }
        }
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
