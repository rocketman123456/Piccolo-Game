#pragma once

#include "editor/include/editor.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/render/window_system.h"
#include <imgui_internal.h>
#include "game_runtime.h"
#include "building_editor.h"
#include "item_editor.h"
#include "room_editor.h"
#include "person_editor.h"

namespace Piccolo
{
    class EditorProject
    {
    public:
        EditorProject(PiccoloEngine& engine, PiccoloEditor& editor)
        {
            // Check before GameRuntime closes the panel, not during the later editor shortcut pass.
            g_runtime_global_context.m_window_system->registerOnKeyFunc([this](int key, int, int action, int) {
                if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && m_game.ownsEscape())
                    ImGui::SetKeyOwner(ImGuiKey_Escape, ImGuiKeyOwner_Any, ImGuiInputFlags_LockUntilRelease);
            });
            m_game.attach(engine);
            editor.setGameOverlay([this](float x, float y, float w, float h) { return m_game.drawOverlay(x, y, w, h); });
            editor.registerAssetTool(std::make_unique<Narusaka::ItemEditor>(PICCOLO_GAME_SOURCE));
            editor.registerAssetTool(std::make_unique<Narusaka::PersonEditor>(PICCOLO_GAME_SOURCE));
            editor.registerAssetTool(std::make_unique<Narusaka::PersonEditor>(
                PICCOLO_GAME_SOURCE, Narusaka::PersonEditor::Kind::Animal));
            auto rooms=std::make_unique<Narusaka::RoomEditor>(PICCOLO_GAME_SOURCE);
            auto buildings=std::make_unique<Narusaka::BuildingEditor>(PICCOLO_GAME_SOURCE);
            buildings->openRoom=[studio=rooms.get()](const std::string& name) { studio->openInstance({},name); };
            m_game.roomPreview=[studio=rooms.get()] { return studio->playDraft(); };
            editor.registerAssetTool(std::move(buildings));
            editor.registerAssetTool(std::move(rooms));
            editor.registerAssetTool(std::make_unique<Narusaka::BuildingEditor>(
                PICCOLO_GAME_SOURCE, Narusaka::BuildingEditor::Kind::Environment));
        }

    private:
        Narusaka::GameRuntime m_game;
    };
} // namespace Piccolo
