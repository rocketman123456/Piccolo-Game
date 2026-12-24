#include "editor/include/editor_ui.h"

#include "editor/include/editor_global_context.h"
#include "editor/include/editor_scene_manager.h"
#include "editor/include/editor_widgets.h"
#include "runtime/engine.h"
#include "runtime/function/character/character.h"
#include "runtime/function/framework/component/animation/animation_component.h"
#include "runtime/function/framework/component/door/door_component.h"
#include "runtime/function/framework/component/world_layer_component.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"

#include <algorithm>
#include <filesystem>

namespace Piccolo
{
    using namespace EditorWidgets;
    namespace
    {
        void label(ImVec2 p, float width, const std::string& text, ImU32 color)
        {
            auto* draw = ImGui::GetWindowDrawList();
            draw->PushClipRect(p, {p.x + std::max(1.f, width), p.y + ImGui::GetTextLineHeight() + 2}, true);
            draw->AddText(p, color, text.c_str());
            draw->PopClipRect();
        }

        bool isLevel(const EditorFileNode& node)
        {
            return node.m_file_type == "level" && std::filesystem::path(node.m_file_path).extension() == ".json";
        }

        const EditorFileNode* findFolder(const EditorFileNode& node, const std::string& path)
        {
            if (node.m_file_path == path)
                return &node;
            for (const auto& child : node.m_child_nodes)
                if (child->m_file_type == "Folder")
                    if (const auto* found = findFolder(*child, path))
                        return found;
            return nullptr;
        }
    } // namespace

    void EditorUI::drawHierarchy()
    {
        if (!m_show_hierarchy)
            return;
        const bool visible = ImGui::Begin("Hierarchy", &m_show_hierarchy);
        auto       active  = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        auto*      scene   = g_editor_global_context.m_scene_manager;
        if (visible && active)
        {
            auto player = active->getCurrentActiveCharacter().lock();
            search("Search objects", m_object_search, sizeof(m_object_search),
                   ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x - 28.f);
            ImGui::SameLine();
            if (tool(Icon::Person, "Animated", "Show only objects with animation", m_animated_only, true))
                m_animated_only = !m_animated_only;
            const auto&            ids = active->getObjectIDs();
            std::vector<GObjectID> results;
            for (auto id : ids)
            {
                const auto object = active->getGObjectByID(id).lock();
                if (object && (!m_animated_only || object->tryGetComponent(AnimationComponent)) &&
                    matches(object->getName(), m_object_search))
                    results.push_back(id);
            }
            const auto name = levelName(active->getLevelResUrl());
            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("%s", m_animated_only ? "Animated" : name.c_str());
            ImGui::SameLine(std::max(ImGui::GetCursorPosX() + 8, ImGui::GetWindowWidth() - 68));
            ImGui::TextDisabled("%zu / %zu", results.size(), ids.size());
            ImGui::Separator();
            const auto selection = scene->getSelectedObjectID();
            const bool reveal    = selection != m_last_selection;
            m_last_selection     = selection;
            ImGui::BeginChild("##objects");
            if (results.empty())
                ImGui::TextDisabled("No matching objects");
            const float h = ImGui::GetFrameHeight();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 1});
            ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(36, 74, 77, 255));
            ImGuiListClipper clipper;
            clipper.Begin(static_cast<int>(results.size()), h + 1);
            if (reveal)
            {
                const auto it = std::find(results.begin(), results.end(), selection);
                if (it != results.end())
                    clipper.IncludeItemByIndex(static_cast<int>(it - results.begin()));
            }
            while (clipper.Step())
            {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
                {
                    const auto id        = results[i];
                    auto       object    = active->getGObjectByID(id).lock();
                    const bool selected  = selection == id;
                    const bool character = player && player->getObjectID() == id;
                    const bool animated  = m_animated_only || object->tryGetComponent(AnimationComponent);
                    const bool door      = object->tryGetComponent(DoorComponent);
                    auto*      layer     = object->tryGetComponent(WorldLayerComponent);
                    const bool hidden    = layer && layer->m_alternate != active->isAlternateLayer();
                    const auto color     = character ? accent : door ? warm : blue;
                    ImGui::PushID(static_cast<int>(id));
                    const auto  p     = ImGui::GetCursorScreenPos();
                    const float width = ImGui::GetContentRegionAvail().x;
                    if (ImGui::Selectable("##row", selected, ImGuiSelectableFlags_AllowDoubleClick, {0, h}))
                    {
                        scene->onGObjectSelected(id);
                        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                            scene->focusSelection();
                    }
                    if (selected && reveal)
                        ImGui::SetScrollHereY();
                    if (ImGui::BeginPopupContextItem())
                    {
                        scene->onGObjectSelected(id);
                        if (ImGui::MenuItem("Frame selection", "F", false, g_is_editor_mode))
                            scene->focusSelection();
                        if (assetTool && assetTool->supports(*object) &&
                            ImGui::MenuItem(assetTool->title(), nullptr, false, g_is_editor_mode))
                            assetTool->openAsset(object->getDefinition());
                        if (ImGui::MenuItem("Delete", "Del", false, g_is_editor_mode && active->canDeleteGObject(id)))
                            requestDelete();
                        ImGui::EndPopup();
                    }
                    ImGui::SetItemTooltip(
                        "%s   #%zu\n%s", object->getName().c_str(), id, object->getDefinition().c_str());
                    icon(character || animated ? Icon::Person :
                         door      ? Icon::Door :
                                     Icon::Cube,
                         {p.x + 13, p.y + h * .5f},
                         6.5f,
                         hidden ? muted : color);
                    label({p.x + 29, p.y + 5},
                          width - (layer ? 52 : 30),
                          object->getName().empty() ? "(unnamed)" : object->getName(),
                          hidden   ? muted :
                          selected ? accent :
                                     ImGui::GetColorU32(ImGuiCol_Text));
                    if (layer)
                        label({p.x + width - 17, p.y + 5}, 16, layer->m_alternate ? "B" : "A", hidden ? muted : accent);
                    ImGui::PopID();
                }
            }
            ImGui::PopStyleColor();
            ImGui::PopStyleVar();
            if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
                scene->onGObjectSelected(k_invalid_gobject_id);
            ImGui::EndChild();
        }
        else if (visible)
            ImGui::TextDisabled("No active level");
        ImGui::End();
    }

    void EditorUI::addObject(const EditorFileNode& node)
    {
        auto active = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        if (!active || !g_is_editor_mode || node.m_file_type != "object")
            return;
        ObjectInstanceRes instance;
        instance.m_definition = node.m_file_path;
        const auto  base      = std::filesystem::path(node.m_file_name).stem().stem().string();
        const auto& objects   = active->getAllGObjects();
        size_t      index     = 1;
        do
        {
            instance.m_name = base + "_" + std::to_string(index++);
        } while (std::any_of(objects.begin(), objects.end(), [&](const auto& entry) {
            return entry.second->getName() == instance.m_name;
        }));
        const auto id = active->createObject(instance);
        if (id == k_invalid_gobject_id)
        {
            notify("Could not add " + node.m_file_name + ". Check the engine log.", true);
            return;
        }
        std::string error;
        auto edit = ObjectEdit::capture(*active, id, true, error);
        if (!edit)
        {
            active->deleteGObjectByID(id);
            notify(error, true);
            return;
        }
        m_history.record(m_history.target(id), "Create " + instance.m_name, 0, std::move(*edit));
        m_object_search[0] = 0;
        m_animated_only    = false;
        g_editor_global_context.m_scene_manager->onGObjectSelected(id);
        notify("Added " + instance.m_name);
    }

    void EditorUI::drawLevelPicker()
    {
        constexpr const char* title = "Open Level";
        if (m_open_picker)
        {
            m_open_picker = false;
            m_files.buildEngineFileTree();
            m_next_scan = ImGui::GetTime() + 3;
            m_level_search[0] = 0;
            ImGui::OpenPopup(title);
        }
        if (!ImGui::IsPopupOpen(title))
            return;

        const auto* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
        ImGui::SetNextWindowSize({std::min(530.f, vp->WorkSize.x * .9f), 0});
        if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            return;

        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        const bool enter = search("Search levels", m_level_search, sizeof(m_level_search),
                                  ImGui::GetContentRegionAvail().x - 38);
        ImGui::SameLine();
        if (tool(Icon::Refresh, "Refresh", "Rescan levels", false, true))
            m_files.buildEngineFileTree();

        const auto active = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
        std::vector<const EditorFileNode*> levels;
        const EditorFileNode* candidate = nullptr;
        size_t alternatives = 0;
        for (const auto& file : m_files.getFiles())
        {
            if (!isLevel(*file) || !matches(file->m_file_path, m_level_search))
                continue;
            levels.push_back(file.get());
            if (!active || active->getLevelResUrl() != file->m_file_path)
            {
                ++alternatives;
                candidate = file.get();
            }
        }
        const auto count = levels.size();
        ImGui::Spacing();
        const float rows = std::clamp(static_cast<float>(count), 2.f, 6.f);
        ImGui::BeginChild("##level_list", {0, std::min(rows * 55.f + 2.f, vp->WorkSize.y * .55f)});
        std::string choice;
        for (const auto* file : levels)
        {
            const auto& path = file->m_file_path;
            const bool current = active && active->getLevelResUrl() == path;
            const auto p = ImGui::GetCursorScreenPos();
            const float width = ImGui::GetContentRegionAvail().x;
            ImGui::PushID(path.c_str());
            if (ImGui::Selectable("##level", current, ImGuiSelectableFlags_NoAutoClosePopups, {0, 50}) && !current)
                choice = path;
            ImGui::SetItemTooltip("%s", path.c_str());
            icon(Icon::Document, {p.x + 18, p.y + 25}, 10, current ? accent : blue);
            label({p.x + 38, p.y + 7}, width - (current ? 118.f : 46.f), levelName(path),
                  ImGui::GetColorU32(ImGuiCol_Text));
            label({p.x + 38, p.y + 26}, width - 46.f, path, muted);
            if (current)
                label({p.x + width - 66, p.y + 7}, 62, "Current", accent);
            ImGui::PopID();
        }
        if (count == 0)
            ImGui::TextDisabled("%s", m_level_search[0] ? "No matching levels" : "No .level.json files in Assets");
        ImGui::EndChild();
        ImGui::Separator();
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%d %s", static_cast<int>(count), count == 1 ? "level" : "levels");
        if (alternatives == 1)
        {
            if (enter)
                choice = candidate->m_file_path;
            if (ImGui::GetContentRegionAvail().x > 275.f)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("  Enter to open");
            }
        }
        ImGui::SameLine();
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.f, ImGui::GetContentRegionAvail().x - 90));
        if (ImGui::Button("Cancel", {90, 0}) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        else if (!choice.empty())
        {
            requestLevel(choice);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    void EditorUI::drawAssets()
    {
        if (!m_show_assets)
            return;
        if (!ImGui::Begin("Assets", &m_show_assets))
        {
            ImGui::End();
            return;
        }
        const float width        = ImGui::GetContentRegionAvail().x;
        const bool  narrow       = width < 460;
        const float filter_width = narrow ? width - 34 : std::min(width * .43f, 280.f);
        search("Search assets", m_asset_search, sizeof(m_asset_search), filter_width);
        ImGui::SameLine();
        const bool refresh = tool(Icon::Refresh, "Refresh", "Rescan assets", false, true);
        if (refresh || ImGui::GetTime() >= m_next_scan)
        {
            m_files.buildEngineFileTree();
            m_next_scan = ImGui::GetTime() + 3;
        }
        const auto* root   = m_files.getEditorRootNode();
        const auto* folder = findFolder(*root, m_folder);
        if (!folder)
            folder = root;
        if (!narrow)
            ImGui::SameLine();
        ImGui::Checkbox("Objects", &m_objects_only);
        const bool filtered = m_asset_search[0] || m_objects_only;
        if (!narrow || width > 180)
            ImGui::SameLine();
        if (!filtered && folder != root)
        {
            if (ImGui::Button("Up"))
                m_folder = std::filesystem::path(folder->m_file_path).parent_path().generic_string();
            ImGui::SameLine();
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", filtered ? "All folders" : folder->m_file_path.c_str());
        ImGui::Separator();
        const auto& items = filtered ? m_files.getFiles() : folder->m_child_nodes;
        ImGui::BeginChild("##files");
        int       count = 0;
        const int cols  = std::max(1, static_cast<int>(ImGui::GetContentRegionAvail().x / (filtered ? 205.f : 133.f)));
        if (ImGui::BeginTable("##grid", cols, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoSavedSettings))
        {
            for (const auto& item : items)
            {
                const auto& node      = *item;
                const bool  directory = node.m_file_type == "Folder";
                const bool  object    = node.m_file_type == "object";
                const bool  is_level  = isLevel(node);
                if ((m_objects_only && !object) || !matches(node.m_file_path, m_asset_search))
                    continue;
                ++count;
                ImGui::TableNextColumn();
                ImGui::PushID(node.m_file_path.c_str());
                const auto  p        = ImGui::GetCursorScreenPos();
                const float cell     = ImGui::GetContentRegionAvail().x;
                const bool  selected = m_selected_path == node.m_file_path;
                const bool  large    = directory && !narrow && ImGui::GetWindowHeight() >= 73;
                const float height   = large ? 66.f : 36.f;
                if (ImGui::Selectable("##asset", selected, ImGuiSelectableFlags_AllowDoubleClick, {0, height}))
                {
                    m_selected_path = node.m_file_path;
                    if (directory)
                        m_folder = node.m_file_path;
                    else if (object && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        addObject(node);
                    else if (is_level && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        requestLevel(node.m_file_path);
                    else if (g_is_editor_mode && assetTool && node.m_file_type == assetTool->assetType() &&
                             ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        assetTool->openAsset(node.m_file_path);
                }
                ImGui::SetItemTooltip("%s%s", node.m_file_path.c_str(),
                                      object ? "\nDouble-click to add to scene" :
                                      is_level ? "\nDouble-click to open level" : "");
                if (ImGui::BeginPopupContextItem())
                {
                    if (object && ImGui::MenuItem("Add to scene", nullptr, false, g_is_editor_mode))
                        addObject(node);
                    if (is_level && ImGui::MenuItem("Open Level", nullptr, false, g_is_editor_mode))
                        requestLevel(node.m_file_path);
                    if (ImGui::MenuItem("Copy path"))
                        ImGui::SetClipboardText(node.m_file_path.c_str());
                    ImGui::EndPopup();
                }
                const float x = large ? cell * .5f : 14.f;
                icon(directory ? Icon::Folder :
                     object    ? Icon::Cube :
                                 Icon::Document,
                     {p.x + x, p.y + (large ? 21.f : height * .5f)},
                     large ? 18.f : 9.f,
                     directory ? warm :
                     object    ? blue :
                     is_level  ? accent : muted);
                const float offset =
                    large ? std::max(0.f, x - ImGui::CalcTextSize(node.m_file_name.c_str()).x * .5f) : 32.f;
                label({p.x + offset, p.y + (large ? 44.f : 10.f)},
                      cell - offset,
                      node.m_file_name,
                      ImGui::GetColorU32(ImGuiCol_Text));
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
        if (!count)
            ImGui::TextDisabled("No matching assets");
        ImGui::EndChild();
        ImGui::End();
    }
} // namespace Piccolo
