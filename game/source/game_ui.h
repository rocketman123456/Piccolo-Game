#pragma once
#include "game_runtime.h"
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

    class GameUI final : public WindowUI
    {
    public:
        GameRuntime game;

        void initialize(WindowUIInitInfo info) override
        {
            GameCanvas::initialize(*this, info, 19.f);
        }

        void preRender() override
        {
            const auto viewport = GameCanvas::displaySize();
            auto& ctx = g_runtime_global_context;
            if (ctx.m_render_debug_config->sound_sources)
                drawSoundSources(*ImGui::GetForegroundDrawList(), *ctx.m_audio_system,
                                 *ctx.m_render_system->getRenderCamera(), {}, viewport);
            game.drawDebugPanel();
            if (game.drawStory(0,0,viewport.x,viewport.y))
                return;
            auto level = g_runtime_global_context.m_world_manager->getCurrentActiveLevel().lock();
            if (level && !level->getInteractionPrompt().empty())
            {
                GameCanvas canvas;
                const auto& text = level->getInteractionPrompt();
                const auto size = canvas.measure(text);
                const float x = (viewport.x - size.x) / 2.f, y = viewport.y - size.y - 48.f;
                canvas.fill({x-16, y-9}, {x+size.x+16, y+size.y+9}, rgba(21,37,46,231), 9.f);
                canvas.text({x,y}, rgba(255,234,168), text);
            }
        }
    };
}
