#include "person_editor.h"

#include <imgui.h>
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace Narusaka
{
    namespace
    {
        // These keys represent document operations, not fields in the saved recipe.
        constexpr auto outfit_set = "#outfit";

        bool segment(const char* text, bool selected, float width)
        {
            if (selected)
            {
                ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(39, 122, 119, 255));
                ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(245, 255, 252, 255));
            }
            const bool clicked = ImGui::Button(text, {width, 0});
            if (selected) ImGui::PopStyleColor(2);
            return clicked;
        }

        float columnWidth(int count)
        {
            return (ImGui::GetContentRegionAvail().x - (count - 1) * ImGui::GetStyle().ItemSpacing.x) / count;
        }
    } // namespace

    const char* PersonEditor::label(const Json& value) const
    {
        const auto& text = m_catalog["labels"][value.string_value()];
        return text.is_string() ? text.string_value().c_str() : value.string_value().c_str();
    }

    void PersonEditor::apply(const std::string& key, const Json& value)
    {
        m_status.clear();
        if (key.empty())
        {
            std::snprintf(m_name, sizeof(m_name), "%s", value.string_value().c_str());
            if (m_preview.ready()) m_error.clear();
            return;
        }
        if (key == outfit_set)
        {
            for (const auto& [field, item] : value.object_items())
                m_look[field] = item;
        }
        else
            m_look[key] = value;
        if (key == "gait" || key == "action" || key == "tempo" || key == "species")
        {
            m_motion_dirty = true;
            if (key != "tempo") m_preview.selectMotion(key == "action" ? 0 : 1);
        }
        m_pending = true;
    }

    void PersonEditor::change(const std::string& key, const Json& value, unsigned gesture)
    {
        Json before;
        if (key.empty())
            before = m_name;
        else if (key == outfit_set)
        {
            Json::object previous;
            for (const auto& field : value.object_items())
                previous[field.first] = m_look[field.first];
            before = std::move(previous);
        }
        else
            before = m_look[key];
        if (before == value) return;
        m_history.record({key, before, value}, gesture);
        apply(key, value);
    }

    void PersonEditor::choice(const char* key, const char* caption)
    {
        ImGui::PushID(key);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(caption);
        ImGui::SameLine(5 * ImGui::GetFontSize());
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::BeginCombo("##option", label(m_look[key])))
        {
            for (const auto& item : m_catalog["options"][key].array_items())
            {
                const bool current = m_look[key] == item;
                if (ImGui::Selectable(label(item), current)) change(key, item);
                if (current) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::PopID();
    }

    void PersonEditor::slider(const char* key, const char* caption, const char* format)
    {
        const auto& range = m_catalog["ranges"][key];
        int value = m_look[key].int_value();
        ImGui::PushID(key);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(caption);
        ImGui::SameLine(5 * ImGui::GetFontSize());
        ImGui::SetNextItemWidth(-ImGui::GetFrameHeight() - ImGui::GetStyle().ItemSpacing.x);
        if (ImGui::SliderInt("##value", &value, range[0].int_value(), range[1].int_value(), format,
                             ImGuiSliderFlags_AlwaysClamp))
            change(key, value, ImGui::GetItemID());
        ImGui::SameLine();
        if (ImGui::Button("=", {ImGui::GetFrameHeight(), 0})) change(key, range[2]);
        ImGui::SetItemTooltip("恢复默认值: %d", range[2].int_value());
        ImGui::PopID();
    }

    void PersonEditor::swatches(const char* key, const char* caption)
    {
        ImGui::PushID(key);
        ImGui::TextUnformatted(caption);
        ImGui::SameLine();
        ImGui::TextDisabled("%s", label(m_look[key]));
        const auto& options = m_catalog["options"][key].array_items();
        if (options.empty())
        {
            ImGui::PopID();
            return;
        }
        const float gap = 5.f;
        const float available = ImGui::GetContentRegionAvail().x;
        const int columns = std::clamp(int((available + gap) / (ImGui::GetFontSize() + gap + 4)), 1, int(options.size()));
        const float size = std::min(29.f, (available + gap) / columns - gap);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
        int index = 0;
        for (const auto& item : options)
        {
            if (index++ % columns) ImGui::SameLine();
            const auto rgb = m_colors[item.string_value()].int_value();
            const auto color = IM_COL32(rgb >> 16, (rgb >> 8) & 255, rgb & 255, 255);
            if (ImGui::InvisibleButton(item.string_value().c_str(), {size, size})) change(key, item);
            const auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            auto* draw = ImGui::GetWindowDrawList();
            draw->AddRectFilled({a.x+2,a.y+2}, {b.x-2,b.y-2}, color, 4.f);
            if (m_look[key] == item || ImGui::IsItemHovered())
                draw->AddRect(a, b, m_look[key] == item ? IM_COL32(102,229,202,255) : IM_COL32(184,199,214,255), 5.f, 2.f);
            ImGui::SetItemTooltip("%s", label(item));
        }
        ImGui::PopStyleVar();
        ImGui::PopID();
    }

    void PersonEditor::outfits()
    {
        const char* current = "自由搭配";
        const auto& sets = m_catalog["sets"].array_items();
        for (const auto& set : sets)
        {
            const auto& look = set["look"].object_items();
            if (std::all_of(look.begin(), look.end(), [&](const auto& pair) { return m_look[pair.first] == pair.second; }))
                current = set["name"].string_value().c_str();
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("整套替换");
        ImGui::SameLine(5 * ImGui::GetFontSize());
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::BeginCombo("##set", current))
        {
            for (const auto& set : sets)
            {
                const char* name = set["name"].string_value().c_str();
                if (ImGui::Selectable(name, std::strcmp(name, current) == 0)) change(outfit_set, set["look"]);
            }
            ImGui::EndCombo();
        }
    }

    void PersonEditor::accessories()
    {
        const int columns = ImGui::GetContentRegionAvail().x > 21 * ImGui::GetFontSize() ? 3 : 2;
        if (ImGui::BeginTable("##extras", columns, ImGuiTableFlags_NoSavedSettings))
        {
            for (const auto& item : m_catalog["options"]["extras"].array_items())
            {
                ImGui::TableNextColumn();
                const auto& extras = m_look["extras"].array_items();
                const auto it = std::find(extras.begin(), extras.end(), item);
                bool on = it != extras.end();
                if (ImGui::Checkbox(label(item), &on))
                {
                    auto edited = extras;
                    if (on)
                    {
                        for (const auto& group : m_catalog["exclusive"].array_items())
                        {
                            const auto& values=group.array_items();
                            if (std::find(values.begin(),values.end(),item)==values.end()) continue;
                            for (const auto& other:values)
                                edited.erase(std::remove(edited.begin(),edited.end(),other),edited.end());
                        }
                        edited.push_back(item);
                    }
                    else
                        edited.erase(edited.begin() + (it - extras.begin()));
                    change("extras", std::move(edited));
                }
            }
            ImGui::EndTable();
        }
        ImGui::Spacing();
        if (ImGui::Button("清空配饰")) change("extras", Json::array {});
        ImGui::Spacing();
    }

    void PersonEditor::drawFields()
    {
        const auto& panels=m_catalog["panels"].array_items();
        if (panels.empty()) {ImGui::TextDisabled("没有%s面板配置", subject());return;}
        float labelWidth=0;
        for (const auto& panel:panels)
            labelWidth=std::max(labelWidth,ImGui::CalcTextSize(panel["label"].string_value().c_str()).x);
        const int columns=std::min(int(panels.size()),columnWidth(6)>=labelWidth+2*ImGui::GetStyle().FramePadding.x?6:3);
        const float tabWidth=columnWidth(columns);
        for (size_t i=0;i<panels.size();++i)
        {
            if (i%columns) ImGui::SameLine();
            if (segment(panels[i]["label"].string_value().c_str(),m_section==i,tabWidth))
            {
                m_section=i;
                m_preview.focusHead(panels[i]["head"].bool_value());
            }
        }
        ImGui::Spacing();
        ImGui::PushID(int(m_section));
        if (ImGui::BeginChild("##fields",{0,0},ImGuiChildFlags_AlwaysUseWindowPadding))
            for (const auto& field:panels[m_section]["fields"].array_items())
            {
                const auto& type=field[0];
                const auto* title=field[1].string_value().c_str();
                const auto* key=field[2].string_value().c_str();
                if (type=="choice") choice(key,title);
                else if (type=="slider") slider(key,title,field[3]=="cm"?"%d cm":"%d%%");
                else if (type=="color") swatches(key,title);
                else if (type=="title") ImGui::SeparatorText(title);
                else if (type=="note") ImGui::TextWrapped("%s",title);
                else if (type=="sets") outfits();
                else if (type=="extras") accessories();
                else if (type=="segments")
                {
                    const auto& values=m_catalog["options"][key].array_items();
                    const float width=columnWidth(std::max(1,int(values.size())));
                    for (size_t i=0;i<values.size();++i)
                    {
                        if (i) ImGui::SameLine();
                        if (segment(label(values[i]),m_look[key]==values[i],width)) change(key,values[i]);
                    }
                }
            }
        ImGui::EndChild();
        ImGui::PopID();
    }
} // namespace Narusaka
