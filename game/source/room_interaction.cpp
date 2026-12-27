#include "room_runtime.h"
#include "street_demo.h"
#include "runtime/function/audio/audio_system.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/mesh/mesh_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/object/object.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/window_system.h"
#include <imgui.h>
#include <algorithm>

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
        posing=editing=usingPiece=building=false;
        target=SIZE_MAX;
        reachable.clear();
        manualTarget=false;
        draft={};
        panel.reset();
    }
    bool RoomRuntime::key(int key)
    {
        if (modal())
        {
            if (key==GLFW_KEY_ESCAPE || (usingPiece && key==GLFW_KEY_E)) close();
            return true;
        }
        if (!actors || current==SIZE_MAX) return false;
        if (key==GLFW_KEY_TAB && reachable.size()>1)
        {
            auto next=std::find(reachable.begin(),reachable.end(),target);
            target=next==reachable.end() || ++next==reachable.end() ? reachable.front() : *next;
            manualTarget=true;
            timeout=0;
            return true;
        }
        if (key==GLFW_KEY_H || key==GLFW_KEY_K)
        {
            if (!rooms[current].room.editable) { notify("这里是公共房间，不能布置"); return true; }
            draft=rooms[current];
            building=key==GLFW_KEY_K;
            if (building && !builder.open(catalog,draft)) { close(); notify("无法打开建造界面"); return true; }
            timeout=0;
            panel.reset();
            editing=true;
        }
        else if (key==GLFW_KEY_E && target!=SIZE_MAX) interact();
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
        usingPiece=true;
    }
    void RoomRuntime::actions()
    {
        const auto& state=rooms[current];
        const auto& p=state.layout.pieces[target];
        const auto& f=catalog.furniture.at(p.type);
        auto& story=actors->story();
        const auto& a=f.action;
        ImGui::Text("%s   /   %s",f.name.c_str(),story.dateTime().c_str());
        ImGui::Separator();
        auto spend=[&](int minutes,const char* result) {
            if (story.advance(minutes)) { notify(result); close(); }
            else notify("现在无法推进时间");
        };
        if (a=="sit" || a=="sleep")
        {
            if (ImGui::Button(a=="sit"?"休息 15 分钟":"睡 8 小时")) spend(a=="sit"?15:480,"休息结束");
        }
        else if (a=="store" || a=="open")
        {
            ImGui::TextUnformatted(state.room.editable?"点选物品在柜内和家具仓库之间转移":"只能查看公共收纳");
            std::string move;
            bool deposit=false;
            for (bool stock : {false,true})
            {
                ImGui::PushID(int(stock));
                ImGui::TextUnformatted(stock?"仓库 · 存入":"柜内 · 取出");
                if (ImGui::BeginChild("##items",{0,105},ImGuiChildFlags_Borders))
                {
                    for (const auto& [id,n] : stock ? state.layout.stock : p.contents)
                    {
                        if (n<=0 || (stock && !state.room.editable)) continue;
                        const auto label=catalog.furniture.at(id).name+" × "+std::to_string(n)+"##"+id;
                        if (ImGui::Selectable(label.c_str()) && state.room.editable) { move=id; deposit=stock; }
                    }
                }
                ImGui::EndChild();
                ImGui::PopID();
            }
            if (!move.empty())
            {
                auto next=state;
                auto& inside=next.layout.pieces[target].contents;
                auto& stock=next.layout.stock;
                auto& from=deposit?stock:inside;
                auto& to=deposit?inside:stock;
                ++to[move];
                if (!--from.at(move)) from.erase(move);
                if (apply(std::move(next))) notify(deposit?"已存入":"已取出");
            }
        }
        else if (a=="read")
        {
            ImGui::TextWrapped("《港町小志》  清晨的第一班渡船带来了鱼箱和报纸。听见第二声汽笛，商店街的卷帘门才陆续升起。");
            if (ImGui::Button("读完本章 · 10 分钟")) spend(10,"读完了《港町小志》");
        }
        else if (a=="work")
        {
            if (ImGui::Button("整理订单 · 30 分钟 · 收入 12 元"))
            {
                if (story.canAdvance(30) && story.exchange({},12)) spend(30,"完成工作，收入 12 元");
                else notify("现在无法工作");
            }
        }
        else if (a=="cook")
        {
            if (ImGui::Button("做便当 · 20 分钟 · 食材 4 元"))
            {
                if (story.canAdvance(20) && story.exchange({{"meal",1}},-4)) spend(20,"便当已放入背包");
                else notify("余额不足或不能制作");
            }
        }
        else if (a=="eat")
        {
            if (ImGui::Button("吃便当 · 15 分钟"))
            {
                if (!story.canAdvance(15)) notify("现在无法用餐");
                else if (story.exchange({{"meal",-1}})) spend(15,"吃完了便当");
                else notify("请先到炉灶做一份便当");
            }
            if (usingPiece && ImGui::Button("喝汽水")) notify(story.exchange({{"soda",-1}})?"喝了一瓶汽水":"背包里没有汽水");
        }
        else if (a=="sell" || a=="display")
        {
            ImGui::Text("余额 %d 元",story.money());
            for (const auto& [id,_] : story.definition()["shops"]["general"]["stock"].object_items())
            {
                const auto& item=story.definition()["goods"][id];
                ImGui::Text("%s  %d 元  余 %d",item["label"].string_value().c_str(),item["price"].int_value(),story.stock("general",id));
                ImGui::SameLine();
                if (ImGui::Button(("购买##"+id).c_str()))
                {
                    std::string error;
                    if (story.buy("general",id,error)) { notify("已放入背包"); close(); break; }
                    notify(error);
                }
            }
        }
        else if (a=="play")
        {
            ImGui::TextUnformatted("试音");
            for (int note : {60,62,64,65,67,69,71,72})
            {
                if (note!=60) ImGui::SameLine();
                if (ImGui::Button(std::to_string(note).c_str()))
                    if (auto audio=g_runtime_global_context.m_audio_system) audio->play("asset/audio/piano/"+std::to_string(note)+".flac");
            }
        }
        else if (a=="change")
        {
            if (auto level=world.lock())
                if (auto player=level->getCurrentActiveCharacter().lock())
                    if (auto object=player->getObject().lock())
                        if (auto* mesh=object->tryGetComponent(MeshComponent))
                        {
                            for (const auto& [_,other] : level->getAllGObjects())
                            {
                                if (other->getName()!="Ritsu" && other->getName()!="Nao" && other->getName()!="Mio" && other->getName()!="Aki") continue;
                                auto* look=other->tryGetComponent(MeshComponent);
                                if (look && !look->resource().m_sub_meshes.empty() && ImGui::Button(("试穿 · "+other->getName()).c_str()))
                                    mesh->setSkin(look->resource().m_sub_meshes.front());
                            }
                        }
        }
        else
        {
            ImGui::TextWrapped("%s · %s · 第 %d 层",state.room.building.c_str(),f.name.c_str(),state.room.floor);
            ImGui::Text("%.2f × %.2f × %.2f m",f.w,f.d,f.h);
            if (ImGui::Button("仔细调查")) { story.inspect(p.id); close(); }
        }
    }
    bool RoomRuntime::draw(float x,float y,float width,float height)
    {
        if (!modal())
        {
            std::string text;
            if (timeout>0) text=notice;
            else if (current!=SIZE_MAX)
            {
                const auto& state=rooms[current];
                if (target!=SIZE_MAX) text="[E] "+catalog.furniture.at(state.layout.pieces[target].type).name+"   ";
                if (reachable.size()>1) text+="[Tab] 切换   ";
                if (state.room.editable) text+="[K] 建造   [H] 布置房间";
            }
            if (text.empty()) return false;
            prompt.set("prompt",text);
            prompt.draw({x,y},{width,height},false);
            return true;
        }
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
        ImGui::SetNextWindowPos({x+width*.5f,y+height*.5f},ImGuiCond_Always,{.5f,.5f});
        ImGui::SetNextWindowSize(editing?ImVec2(width*.96f,height*.94f):ImVec2(std::min(width*.94f,490.f),0));
        if (ImGui::Begin(editing?"布置房间":"家具互动",nullptr,ImGuiWindowFlags_NoDocking|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings))
        {
            if (ImGui::Button(editing?"取消布置  Esc":posing?"起身  Esc":"离开  Esc")) close();
            if (timeout>0) { ImGui::SameLine(); ImGui::TextWrapped("%s",notice.c_str()); }
            if (editing && panel.draw(catalog,draft,false) && apply(draft)) { close(); notify("布置已保存"); }
            else if (usingPiece) actions();
        }
        ImGui::End();
        return true;
    }
}
