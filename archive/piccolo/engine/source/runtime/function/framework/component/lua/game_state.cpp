#include "game_state.h"
#include "runtime/engine.h"
#include "runtime/function/framework/world/world_manager.h"
#include "runtime/function/global/global_context.h"
#include "runtime/function/story/story.h"
#include "sol/sol.hpp"

namespace Piccolo
{
    namespace
    {
        std::shared_ptr<StoryRuntime> current()
        {
            const auto& world = g_runtime_global_context.m_world_manager;
            return world && !g_is_editor_mode ? world->gameState() : nullptr;
        }

        bool flag(const std::string& id)
        {
            auto state = current();
            if (!state) return false;
            const auto it = state->flags().find(id);
            return it != state->flags().end() && it->second.bool_value();
        }
    }

    void bindLuaGameState(sol::state_view lua)
    {
        auto game = lua.create_named_table("game");
        game.set_function("ready", [] { return bool(current()); });
        game.set_function("quest", [](const std::string& id) -> sol::optional<std::string> {
            auto state = current();
            if (!state) return sol::nullopt;
            const auto it = state->quests().find(id);
            if (it == state->quests().end()) return sol::nullopt;
            return it->second.string_value();
        });
        game.set_function("item_count", [](const std::string& id) {
            auto state = current();
            if (!state) return 0;
            const auto it = state->items().find(id);
            return it == state->items().end() ? 0 : it->second.int_value();
        });
        game.set_function("flag", &flag);
        game.set_function("repaired", [](const std::string& id) { return !id.empty() && flag("repaired." + id); });
        game.set_function("has_clue", [](const std::string& id) {
            auto state = current();
            return state && state->hasClue(id);
        });
        game.set_function("money", [] { auto s = current(); return s ? s->money() : 0; });
        game.set_function("weather", [] { auto s = current(); return s ? s->weather() : std::string(); });
        game.set_function("date_time", [] { auto s = current(); return s ? s->dateTime() : std::string(); });
        game.set_function("hour", [] { auto s = current(); return s ? s->hourOfDay() : 0.; });
        game.set_function("is_night", [] { auto s = current(); return s && s->isNight(); });
        game.set_function("emit", [](const std::string& id) {
            auto state = current();
            return state && state->signal("script", id);
        });
    }
}
