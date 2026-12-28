#include "room_editor.h"
#include "runtime/function/global/global_context.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <imgui.h>
#include <algorithm>

namespace Narusaka
{
    namespace fs=std::filesystem;
    bool RoomEditor::dirty() const
    {
        return draft.room.editable!=original.room.editable || draft.room.preset!=original.room.preset ||
               draft.room.style!=original.room.style || !sameLayout(draft.layout,original.layout);
    }
    void RoomEditor::choose(const Room& room)
    {
        original={room,catalog.layout(room)};
        draft=original;
        panel.reset();
        status.clear();
        discard=false;
    }
    void RoomEditor::open(const std::string& building,const std::string& scene)
    {
        if (!catalog.load(assets)) { original=draft={}; status="无法加载房间目录"; return; }
        const auto active=scene.find("market")!=std::string::npos?"market":scene.find("kitayama")!=std::string::npos?"kitayama":"street";
        for (const auto& room : catalog.rooms)
            if (room.building==building || room.id==building || (!building.empty() && room.source==building) || (building.empty() && room.scene==active))
            { choose(room); return; }
        original=draft={}; status="没有匹配的房屋："+building;
    }
    bool RoomEditor::publish(bool asTemplate)
    {
        status=catalog.validate(draft.room,draft.layout);
        if (!status.empty()) return false;
        const std::string id=asTemplate ? name : draft.room.id;
        if (id.empty() || id.find_first_of("/\\:")!=std::string::npos || id.front()=='.') { status="名称无效"; return false; }
        const fs::path relative=fs::path("rooms")/(asTemplate?"templates":"layouts")/(id+".json");
        const auto runtime=Piccolo::g_runtime_global_context.m_config_manager->getAssetFolder();
        if (!catalog.save(assets/relative,draft)) { status="项目文件写入失败"; return false; }
        if (assets!=runtime && !catalog.save(runtime/relative,draft)) { status="已写入项目，部署失败，请重试"; return false; }
        if (asTemplate)
        {
            catalog.templates["user."+id]=draft.layout;
            catalog.templateRooms["user."+id]=draft.room;
            catalog.presets["user."+id]="自定 · "+id;
            status="已保存模板："+id;
            name[0]=0;
        }
        else
        {
            for (auto& room : catalog.rooms) if (room.id==id) room=draft.room;
            original=draft;
            discard=false;
            status=publishMessage();
        }
        return true;
    }
    bool RoomEditor::draw(bool& visible)
    {
        bool published=false;
        if (previewReady())
        {
            ImGui::BeginDisabled(dirty());
            ImGui::SetNextItemWidth(275);
            if (ImGui::BeginCombo("##room",draft.room.id.c_str()))
            {
                for (const auto& room : catalog.rooms)
                {
                    const std::string label=room.plot?(room.scene=="kitayama"?"北山神社西侧 · 自建宅地##":"南街 · 自建宅地##")+room.id:
                        (room.scene=="market" ? "集市 · " : "港口 · ")+room.building+" · "+std::to_string(room.floor)+" 层##"+room.id;
                    if (ImGui::Selectable(label.c_str(),room.id==draft.room.id)) choose(room);
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("还原")) { draft=original; panel.reset(); status.clear(); discard=false; }
            if (discard)
            {
                if (ImGui::Button("放弃草稿并关闭")) { draft=original; discard=visible=false; }
                ImGui::SameLine();
                if (ImGui::Button("继续编辑")) discard=false;
            }
            if (!draft.room.plot)
            {
                ImGui::SetNextItemWidth(200);
                ImGui::InputTextWithHint("##template","模板名称",name,sizeof(name));
                ImGui::SameLine();
                if (ImGui::Button("另存模板")) publish(true);
            }
            if (dirty()) { ImGui::SameLine(); ImGui::TextUnformatted(playDraft()?"试玩使用草稿":"草稿无效，试玩使用已发布版本"); }
            if (!status.empty()) ImGui::TextWrapped("%s",status.c_str());
            ImGui::Separator();
            if (panel.draw(catalog,draft)) published=publish(false);
        }
        else ImGui::TextUnformatted(status.c_str());
        return published;
    }
}
