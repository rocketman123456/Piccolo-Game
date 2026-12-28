#include "item_editor.h"
#include "runtime/core/meta/json_format.h"
#include "runtime/engine.h"
#include "runtime/function/ui/ui_document.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"
#include <imgui.h>
#include <fstream>
#include <cstdio>

namespace Narusaka
{
    using namespace Piccolo;
    namespace
    {
        constexpr auto catalog="asset/items.json", story="asset/scripts/kitayama_story.json";
        std::string readFile(const std::filesystem::path& p)
        {
            std::ifstream file(p);
            return std::string(std::istreambuf_iterator<char>(file),{});
        }
    }
    void ItemEditor::openAsset(const std::string&)
    {
        focusDraft();
        if (modified) return;
        selected=0;
        items.clear();
        original=Json::parse(readFile(root/catalog),status);
        if (status.empty()) parseCatalog(original,items,status);
    }
    bool ItemEditor::publish()
    {
        Json::array rows;
        Json::object names;
        for (auto& d:items)
        {
            Json::object row{{"id",d.id},{"name",d.name},{"description",d.description},{"category",d.category},
                {"icon",d.icon},{"crop",d.crop},{"limit",d.limit},{"price",d.price},{"grant",d.grant},{"durability",d.durability}};
            if (!d.action.empty()) row["action"]=d.action;
            if (!d.recipe.empty()) row["recipe"]=Json::array(d.recipe.begin(),d.recipe.end());
            rows.emplace_back(std::move(row));
            names[d.id]=d.name;
        }
        Json next(std::move(rows));
        std::vector<ItemDef> validated;
        if (!parseCatalog(next,validated,status)) return false;
        if (Json::parse(readFile(root/catalog),status)!=original) { status="物品表已被外部修改，请重新加载"; return false; }
        auto script=Json::parse(readFile(root/story),status).object_items();
        if (!status.empty() || !script["items"].is_object()) { status="无法读取北山剧情"; return false; }
        auto ids=script["items"].object_items();
        script.erase("items");
        const auto refs=Json(script).dump();
        for (const auto& row:original.array_items())
        {
            auto id=row["id"].string_value();
            if (names.count(id)) continue;
            if (refs.find(Json(id).dump())!=std::string::npos) { status="剧情仍在引用："+id; return false; }
            ids.erase(id);
        }
        for (const auto& [id,name]:names) ids[id]=name;
        script["items"]=std::move(ids);
        std::string data,scriptData;
        formatJson(next,data);
        formatJson(script,scriptData);
        struct File { std::filesystem::path path; std::string old; };
        std::vector<File> written;
        auto output=g_runtime_global_context.m_config_manager->getRootFolder();
        for (const auto& dir:{root,output})
        {
            if (!written.empty() && dir==root) continue;
            for (auto name:{story,catalog})
            {
                auto path=dir/name;
                auto old=readFile(path);
                if (old.empty() || !AssetManager::writeJson(path,name==story?scriptData:data))
                {
                    status="发布失败："+path.string();
                    for (auto it=written.rbegin();it!=written.rend();++it)
                        if (!AssetManager::writeJson(it->path,it->old)) status+="；无法回退 "+it->path.string();
                    return false;
                }
                written.push_back({path,std::move(old)});
            }
        }
        original=std::move(next);
        modified=false;
        status=publishMessage();
        return true;
    }
    bool ItemEditor::draw(unsigned dock)
    {
        active=drew=false;
        if (!m_visible) return false;
        if (focus) { ImGui::SetNextWindowFocus(); focus=false; }
        ImGui::SetNextWindowDockID(dock,ImGuiCond_FirstUseEver);
        bool open=true,published=false;
        const bool shown=ImGui::Begin(title(),&open,modified?ImGuiWindowFlags_UnsavedDocument:0);
        active=ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (!keepOpen(open))
        {
            if (modified) ImGui::OpenPopup("放弃未发布修改？");
            else m_visible=false;
        }
        if (ImGui::BeginPopupModal("放弃未发布修改？",nullptr,ImGuiWindowFlags_AlwaysAutoResize))
        {
            if (ImGui::Button("放弃并关闭")) { modified=m_visible=false; ImGui::CloseCurrentPopup(); }
            ImGui::SameLine();
            if (ImGui::Button("继续编辑")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
        if (!shown || items.empty())
        {
            if (shown) ImGui::TextWrapped("%s",status.c_str());
            ImGui::End(); return false;
        }
        if (ImGui::Button("校验并发布")) published=publish();
        ImGui::SameLine();
        if (ImGui::Button("新增"))
        {
            items.push_back({"new_item","新物品","material","材料","wood",20});
            selected=int(items.size())-1; modified=true;
        }
        ImGui::SameLine();
        const auto& type=items[selected].category;
        if ((type=="seed" || type=="crop" || type=="material") && ImGui::Button("复制"))
        {
            auto copy=items[selected]; copy.id+="_copy"; copy.name+="副本";
            items.push_back(std::move(copy)); selected=int(items.size())-1; modified=true;
        }
        if (selected>=int(std::size(icons)))
        {
            ImGui::SameLine();
            if (ImGui::Button("删除")) { items.erase(items.begin()+selected); --selected; modified=true; }
        }
        if (!status.empty()) ImGui::TextWrapped("%s",status.c_str());
        ImGui::Separator();
        ImGui::BeginChild("directory",{166,0});
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##query","搜索名称或 ID",query,sizeof(query));
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##category",filter?categoryNames[filter-1]:"全部分类"))
        {
            for (int i=0;i<=6;++i) if (ImGui::Selectable(i?categoryNames[i-1]:"全部分类",filter==i)) filter=i;
            ImGui::EndCombo();
        }
        for (int i=0;i<int(items.size());++i)
        {
            const auto& d=items[i];
            if ((filter && d.category!=categories[filter-1]) || (d.name.find(query)==std::string::npos && d.id.find(query)==std::string::npos)) continue;
            ImGui::PushID(i);
            if (ImGui::Selectable(d.name.c_str(),selected==i)) selected=i;
            ImGui::PopID();
        }
        ImGui::EndChild(); ImGui::SameLine();
        ImGui::BeginChild("details");
        auto& d=items[selected];
        auto p=ImGui::GetCursorScreenPos();
        GameCanvas canvas;
        drawItemIcon(canvas,{{p.x,p.y},{48,48}},d.icon);
        drew=true;
        ImGui::Dummy({52,48}); ImGui::SameLine();
        ImGui::Text("%s\n%s",d.name.c_str(),d.id.c_str());
        ImGui::PushItemWidth(-104);
        auto text=[&](const char* label,std::string& value) {
            char buf[1024]; std::snprintf(buf,sizeof(buf),"%s",value.c_str());
            if (ImGui::InputText(label,buf,sizeof(buf))) { value=buf; modified=true; }
        };
        if (selected>=int(std::size(icons))) text("物品 ID",d.id);
        text("名称",d.name); text("说明",d.description);
        if (ImGui::BeginCombo("图标",d.icon.c_str()))
        {
            for (auto icon:icons) if (ImGui::Selectable(icon,d.icon==icon)) { d.icon=icon; modified=true; }
            ImGui::EndCombo();
        }
        if (selected>=int(std::size(icons)) && ImGui::BeginCombo("分类",d.category.c_str()))
        {
            for (int i=1;i<=3;++i) if (ImGui::Selectable(categoryNames[i],d.category==categories[i]))
            {
                d.category=categories[i]; d.crop=i==1?"turnip":"";
                if (i==1) d.price=0;
                modified=true;
            }
            ImGui::EndCombo();
        }
        if (d.category=="seed" && ImGui::BeginCombo("作物",d.crop.c_str()))
        {
            for (const auto& c:crops)
                if (ImGui::Selectable(items[c.produce].name.c_str(),d.crop==items[c.produce].id))
                { d.crop=items[c.produce].id; modified=true; }
            ImGui::EndCombo();
        }
        modified|=ImGui::InputInt("堆叠上限",&d.limit);
        modified|=ImGui::InputInt("出售单价",&d.price);
        if (d.category=="tool") modified|=ImGui::InputInt("耐久上限",&d.durability);
        modified|=ImGui::InputInt("试玩赠送",&d.grant);
        ImGui::PopItemWidth();
        ImGui::TextWrapped("试玩赠送仅在重新进入 Play 时生效。删除或更改 ID 前，请检查已有存档。 ");
        ImGui::EndChild(); ImGui::End();
        return published;
    }
}
