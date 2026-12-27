#pragma once
#include "game_runtime.h"
#include "game_text.h"
#include "runtime/engine.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/framework/level/level.h"
#include "runtime/function/render/render_system.h"
#include "runtime/function/render/window_system.h"
#include "runtime/function/ui/game_canvas.h"
#include "runtime/function/ui/world_overlay.h"
#include "runtime/function/render/render_debug_config.h"
#include <imgui.h>

namespace Narusaka
{
    using namespace Piccolo;

    class GameUI : public WindowUI
    {
    public:
        GameRuntime game;

        void initialize(WindowUIInitInfo info) override
        {
            GameCanvas::initialize(*this, info, 19.f);
            Text::initialize();
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
        }

        void preRender() override
        {
            const auto viewport = GameCanvas::displaySize();
            auto& ctx = g_runtime_global_context;
            if (ctx.m_render_debug_config->sound_sources)
                drawSoundSources(*ImGui::GetForegroundDrawList(), *ctx.m_audio_system,
                                 *ctx.m_render_system->getRenderCamera(), {}, viewport);
            game.drawDebugPanel();
            game.drawOverlay(0,0,viewport.x,viewport.y);
        }
    };
}
