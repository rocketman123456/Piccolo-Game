#include "room_runtime.h"
#include "street_demo.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/window_system.h"
#include <algorithm>
#include <cstdio>

namespace Narusaka
{
    using namespace Piccolo;
    void RoomRuntime::notify(std::string text)
    {
        notice=std::move(text);
        timeout=3;
    }
    void RoomRuntime::close()
    {
        if (posing && actors) actors->endPlayerPose();
        if (editing)
        {
            clearDraft();
            const auto& saved=rooms[current];
            if (draft.room.plot && !sameLayout(draft.layout,saved.layout))
            {
                plotDrafts.insert_or_assign(saved.room.id,std::move(draft));
                notify("草稿已暂存 · 离开场景前请保存");
            }
        }
        posing=editing=usingPiece=building=false;
        target=SIZE_MAX;
        reachable.clear();
        manualTarget=false;
        draft={};
        options.clear();
        decor.reset();
    }
    bool RoomRuntime::cycleTarget()
    {
        if (!multipleTargets()) return false;
        auto next=std::find(reachable.begin(),reachable.end(),target)+1;
        manualTarget=next!=reachable.end();
        target=manualTarget ? *next : reachable.front();
        timeout=0;
        return manualTarget;
    }
    std::string RoomRuntime::targetHint() const
    {
        const auto& p=rooms[current].layout.pieces[target];
        const auto& f=catalog.furniture.at(p.type);
        const auto& a=f.action;
        const char* verb=a=="sit" ? "坐下" : a=="sleep" ? "躺下" : a=="switch" ? (p.on?"关闭":"开启") :
                         a=="store" || a=="open" ? "打开" : a.empty() ? "调查" : "使用";
        return std::string("[E] ")+verb+" · "+f.name;
    }
    bool RoomRuntime::key(int key)
    {
        if (editing)
        {
            if (building) {if (key==GLFW_KEY_ESCAPE) close();return true;}
            decor.key(key);
            if (decor.cancelled()) close();
            return true;
        }
        if (usingPiece)
        {
            if (key==GLFW_KEY_ESCAPE) close();
            else if (key==GLFW_KEY_E || key==GLFW_KEY_ENTER) activate();
            else if (key==GLFW_KEY_LEFT || key==GLFW_KEY_UP) select(-1);
            else if (key==GLFW_KEY_RIGHT || key==GLFW_KEY_DOWN || key==GLFW_KEY_TAB) select(1);
            return true;
        }
        if (!actors || current==SIZE_MAX) return false;
        if (key==GLFW_KEY_TAB && multipleTargets()) { cycleTarget(); return true; }
        if (key==GLFW_KEY_H || key==GLFW_KEY_I || key==GLFW_KEY_K)
        {
            if (!editable()) { notify("这里是公共房间，不能布置"); return true; }
            if (key==GLFW_KEY_K && !canBuild()) return false;
            auto cached=plotDrafts.extract(rooms[current].room.id);
            const bool resume=cached && mayEdit(rooms[current],cached.mapped());
            if (resume) draft=std::move(cached.mapped());
            else draft=rooms[current];
            building=key==GLFW_KEY_K;
            if (building && !builder.open(catalog,draft)) {close();notify("无法打开建造界面");return true;}
            decor.reset();
            entry=pickup=world.lock()->getCurrentActiveCharacter().lock()->getPosition();
            decor.setOccupants(occupants());
            if (!building) decor.key(key);
            timeout=0;
            if (resume) notify("已恢复宅地草稿");
            editing=true;
            tick(0);
        }
        else if (key==GLFW_KEY_E && hasTarget()) { timeout=0; interact(); }
        else return false;
        if (modal()) actors->stopWalkers();
        return true;
    }
    void RoomRuntime::interact()
    {
        const auto& state=rooms[current];
        const auto& p=state.layout.pieces[target];
        const auto& f=catalog.furniture.at(p.type);
        if (!p.event.empty() && actors->story().inspect(p.event)) return;
        if (f.action=="switch")
        {
            auto next=state;
            const bool on=!p.on;
            next.layout.pieces[target].on=on;
            if (apply(std::move(next))) notify(f.name+(on?" · 已开启":" · 已关闭"));
            return;
        }
        if (f.action=="sit" || f.action=="sleep")
        {
            if (actors->seatBusy(state.room.id,p.id) || !actors->beginPlayerPose(world.lock(),state,p))
            { notify("此处已被占用或无法靠近"); return; }
            posing=true;
        }
        selected=0;
        prepareActions();
        usingPiece=!options.empty();
    }
    void RoomRuntime::prepareActions()
    {
        const auto& state=rooms[current];
        const auto& p=state.layout.pieces[target];
        const auto& f=catalog.furniture.at(p.type);
        const auto& a=f.action;
        auto& story=actors->story();
        options.clear();
        if (posing) options={{"起身"},{a=="sit"?"休息 15 分钟":"睡 8 小时"}};
        else if (a=="store" || a=="open")
        {
            for (bool deposit : {false,true})
            {
                if (deposit && !editable()) break;
                for (const auto& [id,n] : deposit ? state.layout.stock : p.contents)
                    if (n>0) options.push_back({(!editable()?"查看 · ":deposit?"存入 · ":"取出 · ")+catalog.furniture.at(id).name+" × "+std::to_string(n),id,deposit});
            }
            if (options.empty()) notify(f.name+"里是空的");
        }
        else if (a=="read") options={{"阅读《港湾小志》 · 10 分钟"}};
        else if (a=="work") options={{"整理订单 · 30 分钟 · 收入 12 元"}};
        else if (a=="cook") options={{"做便当 · 20 分钟 · 食材 4 元"}};
        else if (a=="eat") options={{"吃便当 · 15 分钟"},{"喝汽水"}};
        else if (a=="sell" || a=="display")
        {
            for (const auto& [id,_] : story.definition()["shops"]["general"]["stock"].object_items())
            {
                const auto& item=story.definition()["goods"][id];
                options.push_back({"购买 "+item["label"].string_value()+" · "+std::to_string(item["price"].int_value())+" 元 · 余 "+std::to_string(story.stock("general",id)),id});
            }
            if (options.empty()) notify("暂无商品");
        }
        else if (a=="play")
            for (int note : {60,62,64,65,67,69,71,72}) options.push_back({"试音 · "+std::to_string(note),std::to_string(note)});
        else if (a=="change")
        {
            for (const auto& [_,other] : world.lock()->getAllGObjects())
            {
                const auto& name=other->getName();
                if (name!="Ritsu" && name!="Nao" && name!="Mio" && name!="Aki") continue;
                auto* look=other->tryGetComponent(MeshComponent);
                if (look && !look->resource().m_sub_meshes.empty()) options.push_back({"试穿 · "+name,name});
            }
            if (options.empty()) notify("暂无可换装扮");
        }
        else if (!story.inspect(p.id))
        {
            char size[96];
            std::snprintf(size,sizeof size," · 第 %d 层 · %.2f × %.2f × %.2f m",state.room.floor,f.w,f.d,f.h);
            notify(state.room.building+" · "+f.name+size);
        }
        selected=std::min(selected,std::max(0,int(options.size())-1));
    }
    void RoomRuntime::select(int direction)
    {
        const int count=int(options.size());
        selected=(selected+direction+count)%count;
        timeout=0;
    }
    void RoomRuntime::activate()
    {
        const auto& state=rooms[current];
        const auto& a=catalog.furniture.at(state.layout.pieces[target].type).action;
        const auto& option=options[selected];
        auto& story=actors->story();
        auto spend=[&](int minutes,const char* result) {
            if (story.advance(minutes)) { close(); notify(result); }
            else notify("现在无法推进时间");
        };
        if (posing)
        {
            if (!selected) close();
            else spend(a=="sit"?15:480,"休息结束");
        }
        else if (a=="store" || a=="open")
        {
            if (!editable()) { close(); return; }
            auto next=state;
            auto& inside=next.layout.pieces[target].contents;
            auto& stock=next.layout.stock;
            auto& from=option.deposit?stock:inside;
            auto& to=option.deposit?inside:stock;
            ++to[option.id];
            if (!--from.at(option.id)) from.erase(option.id);
            if (apply(std::move(next)))
            {
                notify(option.deposit?"已存入":"已取出");
                prepareActions();
            }
        }
        else if (a=="read") spend(10,"清晨的第一班渡船带来了鱼箱和报纸。听见第二声汽笛，商店街的卷帘门才陆续升起。");
        else if (a=="work")
        {
            if (story.canAdvance(30) && story.exchange({},12)) spend(30,"完成工作，收入 12 元");
            else notify("现在无法工作");
        }
        else if (a=="cook")
        {
            if (story.canAdvance(20) && story.exchange({{"meal",1}},-4)) spend(20,"便当已放入背包");
            else notify("余额不足或不能制作");
        }
        else if (a=="eat")
        {
            if (selected) notify(story.exchange({{"soda",-1}})?"喝了一瓶汽水":"背包里没有汽水");
            else if (!story.canAdvance(15)) notify("现在无法用餐");
            else if (story.exchange({{"meal",-1}})) spend(15,"吃完了便当");
            else notify("请先到炉灶做一份便当");
        }
        else if (a=="sell" || a=="display")
        {
            std::string error;
            if (story.buy("general",option.id,error)) { close(); notify("已放入背包"); }
            else notify(error);
        }
        else if (a=="play")
        {
            if (auto audio=g_runtime_global_context.m_audio_system) audio->play("asset/audio/piano/"+option.id+".flac");
        }
        else if (a=="change")
        {
            auto level=world.lock();
            auto player=level->getCurrentActiveCharacter().lock()->getObject().lock();
            if (auto* mesh=player->tryGetComponent(MeshComponent))
                for (const auto& [_,other] : level->getAllGObjects())
                    if (other->getName()==option.id)
                    {
                        mesh->setSkin(other->tryGetComponent(MeshComponent)->resource().m_sub_meshes.front());
                        break;
                    }
        }
    }
    bool RoomRuntime::draw(float x,float y,float width,float height)
    {
        if (building)
        {
            const auto action=builder.draw({x,y},{width,height},timeout>0?notice:"");
            if (action==RoomBuildUI::Cancel) close();
            else if (action!=RoomBuildUI::None)
            {
                if (!builder.compile()) notify("材料过于零碎，请合并相邻区域");
                else if (apply(draft))
                {
                    if (action==RoomBuildUI::Furnish) building=false;
                    else close();
                    notify("建造已保存");
                }
            }
            return true;
        }
        if (editing)
        {
            const bool save=decor.draw(x,y,width,height,catalog,draft,timeout>0?notice:std::string{});
            if (decor.cancelled()) close();
            else if (save && apply(draft)) { close(); notify("布置已保存"); }
            else showDraft();
        }
        else if (usingPiece)
        {
            const auto& f=catalog.furniture.at(rooms[current].layout.pieces[target].type);
            auto label=f.name+"   ·   "+actors->story().dateTime();
            if (f.action=="sell" || f.action=="display") label+="   余额 "+std::to_string(actors->story().money())+" 元";
            if (options.size()>1) label+="    方向键切换  "+std::to_string(selected+1)+" / "+std::to_string(options.size());
            strip.set("label",timeout>0?notice:label);
            strip.set("multiple",options.size()>1);
            strip.set("action","[E]  "+options[selected].text);
            const float scale=std::min(1.f,width/604.f);
            strip.draw({x+(width-580*scale)/2,y+height-112*scale},{580*scale,92*scale},true,scale);
        }
        else if (timeout>0)
        {
            toast.set("prompt",notice);
            toast.draw({x,y},{width,height},false);
        }
        else return false;
        return true;
    }
}
