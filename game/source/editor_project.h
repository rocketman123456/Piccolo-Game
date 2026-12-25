#pragma once

#include "editor/include/editor.h"
#include "game_runtime.h"
#include "building_editor.h"
#include "person_editor.h"

namespace Piccolo
{
    class EditorProject
    {
    public:
        EditorProject(PiccoloEngine& engine, PiccoloEditor& editor)
        {
            m_game.attach(engine);
            editor.setGameOverlay([this](float x, float y, float w, float h) { return m_game.drawStory(x, y, w, h); });
            editor.registerAssetTool(std::make_unique<Narusaka::PersonEditor>(PICCOLO_GAME_SOURCE));
            editor.registerAssetTool(std::make_unique<Narusaka::PersonEditor>(
                PICCOLO_GAME_SOURCE, Narusaka::PersonEditor::Kind::Animal));
            editor.registerAssetTool(std::make_unique<Narusaka::BuildingEditor>(PICCOLO_GAME_SOURCE));
            editor.registerAssetTool(std::make_unique<Narusaka::BuildingEditor>(
                PICCOLO_GAME_SOURCE, Narusaka::BuildingEditor::Kind::Environment));
        }

    private:
        Narusaka::GameRuntime m_game;
    };
} // namespace Piccolo
