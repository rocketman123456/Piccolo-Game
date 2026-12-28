#include "editor/include/editor_ui.h"
#include "editor/include/editor_projects.h"
#include "editor/include/asset_browser.h"
#include "editor/include/asset_picker.h"
#include "runtime/resource/asset_manager/asset_manager.h"
#include "runtime/resource/config_manager/config_manager.h"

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
#include <cstdio>
#include <filesystem>
#include <imgui_internal.h>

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

        void drawThumbnail(const AssetBrowserState::Thumbnail& image, ImVec2 top, float side)
        {
            auto* draw = ImGui::GetWindowDrawList();
            const float scale = side / std::max(image.width, image.height);
            top.x += (side - image.width * scale) * .5f;
            top.y += (side - image.height * scale) * .5f;
            for (int y = 0; y < image.height; ++y)
                for (int x = 0; x < image.width; )
                {
                    const auto* p = image.rgba.data() + 4 * (y * image.width + x);
                    int end = x + 1;
                    while (end < image.width && std::equal(p, p + 4, image.rgba.data() + 4 * (y * image.width + end))) ++end;
                    if (p[3]) draw->AddRectFilled({top.x + x * scale, top.y + y * scale},
                                                {top.x + end * scale, top.y + (y + 1) * scale}, IM_COL32(p[0], p[1], p[2], p[3]));
                    x = end;
                }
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
                        const auto& focus = registry[EditorRegistry::Focus];
                        const auto& remove = registry[EditorRegistry::Delete];
                        if (ImGui::MenuItem(focus.label.c_str(), ImGui::GetKeyChordName(focus.key), false, g_is_editor_mode))
                            scene->focusSelection();
                        for (const auto& editor : registry.tools())
                            if (editor->supports(*object) && ImGui::MenuItem(editor->title(), nullptr, false, g_is_editor_mode))
                                editor->openInstance(object->getDefinition(),object->getName());
                        if (ImGui::MenuItem(remove.label.c_str(), ImGui::GetKeyChordName(remove.key), false,
                                            g_is_editor_mode && active->canDeleteGObject(id)))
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
            if (!isLevel(*file) || !editorProjects.allows(file->m_file_path) || !matches(file->m_file_path, m_level_search))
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
        if (refresh)
        {
            m_files.buildEngineFileTree();
            m_next_scan = ImGui::GetTime() + 3;
        }
        const auto& index = m_files.registry();
        if (!narrow) ImGui::SameLine();
        ImGui::SetNextItemWidth(std::min(width, 165.f));
        if (ImGui::BeginCombo("##asset_type", m_browser.type.empty() ? "All asset types" : m_browser.type.c_str()))
        {
            if (ImGui::Selectable("All asset types", m_browser.type.empty())) m_browser.type.clear();
            for (const auto& [type, paths] : index.types())
                if (!type.empty() && ImGui::Selectable(type.c_str(), m_browser.type == type)) m_browser.type = type;
            ImGui::EndCombo();
        }
        const bool filtered = m_asset_search[0] || !m_browser.type.empty();
        const auto* root = m_files.getEditorRootNode();
        const auto* folder = findFolder(*root, m_folder);
        if (!folder) folder = root;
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
        if (const auto* next = m_files.drawDependencies(m_selected_path))
        {
            m_selected_path = *next;
            m_folder = std::filesystem::path(*next).parent_path().generic_string();
            folder = findFolder(*root, m_folder);
            if (!folder) folder = root;
            m_asset_search[0] = 0;
            m_browser.type.clear();
        }
        const bool searching = m_asset_search[0] || !m_browser.type.empty();
        const auto& items = searching ? m_files.getFiles() : folder->m_child_nodes;
        const auto& typed = index.assetsOfType(m_browser.type);
        const auto& textures = index.assetsOfType("Texture");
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
                if (is_level && !editorProjects.allows(node.m_file_path)) continue;
                if ((!m_browser.type.empty() && !std::binary_search(typed.begin(), typed.end(), node.m_file_path)) ||
                    !matches(node.m_file_path, m_asset_search))
                    continue;
                ++count;
                if (!ImGui::TableNextColumn()) continue;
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
                    else if (g_is_editor_mode && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        if (auto* editor = registry.find(node.m_file_type)) editor->openAsset(node.m_file_path);
                }
                const bool visible = ImGui::IsItemVisible();
                const auto* asset = !visible || directory ? nullptr : index.find(node.m_file_path);
                if (asset && ImGui::BeginDragDropSource())
                {
                    ImGui::SetDragDropPayload(assetDragPayload, asset->reference.c_str(), asset->reference.size() + 1, ImGuiCond_Once);
                    ImGui::TextUnformatted(node.m_file_name.c_str());
                    ImGui::EndDragDropSource();
                }
                ImGui::SetItemTooltip("%s%s", node.m_file_path.c_str(),
                                      object ? "\nDouble-click to add to scene" :
                                      is_level ? "\nDouble-click to open level" : "");
                if (ImGui::BeginPopupContextItem())
                {
                    m_selected_path = node.m_file_path;
                    if (object && ImGui::MenuItem("Add to scene", nullptr, false, g_is_editor_mode))
                        addObject(node);
                    if (is_level && ImGui::MenuItem("Open Level", nullptr, false, g_is_editor_mode))
                        requestLevel(node.m_file_path);
                    if (auto* editor = registry.find(node.m_file_type); editor &&
                        ImGui::MenuItem(editor->title(), nullptr, false, g_is_editor_mode))
                        editor->openAsset(node.m_file_path);
                    if (asset && ImGui::MenuItem("Copy stable reference", nullptr, false, index.storageError().empty()))
                        ImGui::SetClipboardText(asset->reference.c_str());
                    if (asset && ImGui::MenuItem("Move / rename...", nullptr, false, g_is_editor_mode))
                    {
                        m_browser.movePath = asset->path;
                        m_browser.moveId = asset->id;
                        m_browser.moveFingerprint = asset->fingerprint;
                        std::snprintf(m_browser.destination.data(), m_browser.destination.size(), "%s", asset->path.c_str());
                        m_browser.moveError.clear();
                    }
                    if (ImGui::MenuItem("Copy path"))
                        ImGui::SetClipboardText(node.m_file_path.c_str());
                    ImGui::EndPopup();
                }
                if (!visible) { ImGui::PopID(); continue; }
                const float x = large ? cell * .5f : 14.f;
                const bool texture = asset && std::binary_search(textures.begin(), textures.end(), asset->path);
                const auto* thumbnail = texture ? m_browser.thumbnail(*asset, g_runtime_global_context.m_asset_manager->getFullPath(asset->path), ImGui::GetFrameCount()) : nullptr;
                if (thumbnail) drawThumbnail(*thumbnail, {p.x, p.y + 4}, 28);
                else icon(directory ? Icon::Folder :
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
        if (!m_browser.movePath.empty())
        {
            constexpr const char* title = "Move / rename asset";
            if (!ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
            if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize))
            {
                ImGui::Text("From: %s", m_browser.movePath.c_str());
                ImGui::TextDisabled("Enter a project-relative path in an existing asset folder. Keep the file type.");
                ImGui::SetNextItemWidth(std::min(width + 80.f, 520.f));
                ImGui::InputText("Destination", m_browser.destination.data(), m_browser.destination.size());
                if (!m_browser.moveError.empty()) ImGui::TextWrapped("%s", m_browser.moveError.c_str());
                if (ImGui::Button("Move"))
                {
                    auto& manager = *g_runtime_global_context.m_asset_manager;
                    const auto target = std::string(m_browser.destination.data());
                    const auto active = level();
                    std::filesystem::path project;
#ifdef PICCOLO_AUTHORING_ROOT
                    project = PICCOLO_AUTHORING_ROOT;
#endif
                    bool shared = false;
#if defined(PICCOLO_GAME_SOURCE) && defined(PICCOLO_ENGINE_ASSETS)
                    // Shared engine assets are published before the project overlay; renaming an override would resurrect it.
                    std::error_code ec;
                    const auto& config = *g_runtime_global_context.m_config_manager;
                    const auto relative = [&](const std::string& path) {
                        return (config.getRootFolder() / path).lexically_normal().lexically_relative(config.getAssetFolder().lexically_normal());
                    };
                    for (const auto& path : {relative(m_browser.movePath), relative(target)})
                        if (!path.empty() && *path.begin() != ".." && *path.begin() != "level" && *path.begin() != "world" &&
                            std::filesystem::exists(std::filesystem::path(PICCOLO_ENGINE_ASSETS) / path, ec)) shared = true;
#endif
                    if (editorProjects.reserved(m_browser.movePath) || editorProjects.reserved(target))
                        m_browser.moveError = "项目绑定的资源不能在素材库中移动或覆盖。";
                    else if (shared) m_browser.moveError = "Path belongs to the shared engine asset layer.";
                    else if (!g_is_editor_mode || modified() || m_story_editor.modified() || registry.dirty())
                        m_browser.moveError = "Stop play mode and save pending scene or asset changes before moving.";
                    else if (active && active->getLevelResUrl() == m_browser.movePath)
                        m_browser.moveError = "Open another level before moving the current one.";
                    else if (manager.moveAsset(m_browser.movePath, target, m_browser.moveError, project,
                                               m_browser.moveId, m_browser.moveFingerprint))
                    {
                        m_selected_path = target;
                        m_folder = std::filesystem::path(target).parent_path().generic_string();
                        m_browser.type.clear(); m_asset_search[0] = 0;
                        m_files.buildEngineFileTree();
                        notify("Moved asset to " + target);
                        m_browser.movePath.clear(); ImGui::CloseCurrentPopup();
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape))
                { m_browser.movePath.clear(); ImGui::CloseCurrentPopup(); }
                ImGui::EndPopup();
            }
        }
        ImGui::End();
    }
} // namespace Piccolo
